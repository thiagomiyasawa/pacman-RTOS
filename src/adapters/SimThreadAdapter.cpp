#include "adapters/SimThreadAdapter.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

namespace pac {

namespace {

/** Mutex simulado: encapsula std::mutex. */
class SimMutex final : public IMutex {
public:
    /** Trava o mutex (bloqueia ate obter). */
    void lock() override { m_.lock(); }
    /** Libera o mutex. */
    void unlock() override { m_.unlock(); }

private:
    std::mutex m_;
};

/** Semaforo contador simulado com mutex + variavel de condicao. */
class SimSemaphore final : public ISemaphore {
public:
    /** Incrementa o contador e notifica um esperador. */
    void give() override {
        {
            std::lock_guard<std::mutex> lk(m_);
            ++count_;
        }
        cv_.notify_one();
    }
    /** Igual a give() (no PC nao ha restricao de ISR). */
    void giveFromIsr() override { give(); }
    /** Espera o contador ficar positivo e o decrementa. */
    void take() override {
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait(lk, [this] { return count_ > 0; });
        --count_;
    }

private:
    std::mutex m_;
    std::condition_variable cv_;
    unsigned count_{0};
};

/** Thread simples: roda `body` numa std::thread; join no destrutor. */
// Thread simples: nao passa pelo Kernel.
class SimThread final : public IThread {
public:
    /** Parametro body: funcao executada na nova thread. */
    explicit SimThread(std::function<void()> body) : thread_(std::move(body)) {}
    ~SimThread() override { join(); }
    /** Espera a thread terminar, se ainda for juntavel. */
    void join() override {
        if (thread_.joinable()) thread_.join();
    }
    /** Sem efeito: threads simples nao dormem periodicamente. */
    void wake() override {}

private:
    std::thread thread_;
};

/** Prazo "nunca": usado por tarefas dormindo ate wake(). */
constexpr std::int64_t kNever = std::numeric_limits<std::int64_t>::max();

} // namespace

// ---------------------------------------------------------------------------------------------
// Kernel: a thread que simula o gerenciador de threads (escalonador) do RTOS.
// ---------------------------------------------------------------------------------------------
/**
 * Escalonador simulado: uma thread que, a cada instante, executa um ciclo da tarefa pronta de maior
 * prioridade (empate: a que rodou ha mais tempo).
 */
class SimThreadAdapter::Kernel {
public:
    /**
     * Estado de uma tarefa periodica: especificacao, funcao de ciclo, prazo, flags de sono/termino e os
     * semaforos go/done que sincronizam Kernel e thread da tarefa.
     */
    struct Task {
        ThreadSpec spec;
        std::function<std::uint32_t()> cycle;
        // protegidos por Kernel::m_
        std::int64_t deadlineUs{0};  // quando pode rodar de novo
        std::uint64_t lastRun{0};    // ordem da ultima execucao (revezamento entre prioridades iguais)
        bool sleepingForever{false}; // devolveu kSleepUntilWoken
        bool wakeRequested{false};
        bool finished{false};
        bool quit{false};
        std::uint32_t period{0};     // resultado do ultimo ciclo
        SimSemaphore go;             // Kernel -> tarefa: "rode um ciclo"
        SimSemaphore done;           // tarefa -> Kernel: "terminei o ciclo"
    };

    /**
     * Construtor: inicia a thread do Kernel.
     * Parametro owner: adapter dono (usado para nowUs()).
     */
    explicit Kernel(SimThreadAdapter& owner) : owner_(owner), thread_([this] { run(); }) {}

    /** Destrutor: para o laco de escalonamento e manda sair as tarefas ainda ativas. */
    ~Kernel() {
        stop_ = true;
        thread_.join();
        // tarefas que ninguem encerrou: manda sair para nao deixar thread presa
        std::lock_guard<std::mutex> lk(m_);
        for (auto& t : tasks_)
            if (!t->finished) {
                t->quit = true;
                t->go.give();
            }
    }

    /**
     * Registra uma nova tarefa (pronta para rodar ja).
     * Parametro spec: nome/prioridade. Parametro cycle: funcao de ciclo.
     * Retorno: tarefa criada.
     */
    std::shared_ptr<Task> add(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) {
        auto t = std::make_shared<Task>();
        t->spec = spec;
        t->cycle = std::move(cycle);
        t->deadlineUs = owner_.nowUs(); // roda ja
        std::lock_guard<std::mutex> lk(m_);
        tasks_.push_back(t);
        return t;
    }

    /**
     * Pede para acordar a tarefa: se dorme para sempre, torna o prazo agora; senao marca wakeRequested.
     * Parametro t: tarefa a acordar.
     */
    void wake(Task& t) {
        std::lock_guard<std::mutex> lk(m_);
        if (t.finished) return;
        t.wakeRequested = true;
        if (t.sleepingForever) t.deadlineUs = owner_.nowUs();
    }

private:
    /**
     * Laco principal do Kernel. Apos cada ciclo trata o retorno: 0 = termina; kSleepUntilWoken = dorme
     * (ou roda ja se houve wake); demais = prazo absoluto + periodo, sem recuperar atraso maior que 500 ms.
     */
    // Corpo do Kernel: escolhe a tarefa pronta de maior prioridade, roda um ciclo, repete.
    void run() {
        while (!stop_.load()) {
            std::shared_ptr<Task> best;
            {
                std::lock_guard<std::mutex> lk(m_);
                tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [](const auto& t) { return t->finished; }),
                             tasks_.end());
                const std::int64_t now = owner_.nowUs();
                for (auto& t : tasks_) {
                    if (t->deadlineUs > now) continue; // ainda nao venceu
                    if (!best || t->spec.priority > best->spec.priority ||
                        (t->spec.priority == best->spec.priority && t->lastRun < best->lastRun))
                        best = t;
                }
                if (best) {
                    best->wakeRequested = false;
                    best->lastRun = ++runSeq_;
                }
            }
            if (!best) { // ninguem pronto: o tick do sistema (1 ms)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }

            best->go.give(); // a tarefa roda (a unica rodando) ate terminar o ciclo
            best->done.take();

            std::lock_guard<std::mutex> lk(m_);
            const std::int64_t now = owner_.nowUs();
            const std::uint32_t p = best->period;
            if (p == 0) {
                best->finished = true;
            } else if (p == kSleepUntilWoken) {
                best->sleepingForever = true;
                best->deadlineUs = best->wakeRequested ? now : kNever;
            } else {
                best->sleepingForever = false;
                std::int64_t next = best->deadlineUs + static_cast<std::int64_t>(p) * 1000; // prazo absoluto
                if (now - next > 500000) next = now; // muito atrasada: nao tenta recuperar
                best->deadlineUs = next;
            }
        }
    }

    SimThreadAdapter& owner_;
    std::mutex m_;
    std::vector<std::shared_ptr<Task>> tasks_;
    std::uint64_t runSeq_{0};
    std::atomic<bool> stop_{false};
    std::thread thread_; // por ultimo
};

namespace {

// Tarefa periodica: a thread so roda um ciclo quando o Kernel manda.
/** Handle de tarefa periodica: a thread so executa um ciclo quando o Kernel libera o semaforo go. */
class SimPeriodicThread final : public IThread {
public:
    using Kernel = SimThreadAdapter::Kernel;
    /** Parametro kernel: escalonador. Parametro task: estado da tarefa (compartilhado com o Kernel). */
    SimPeriodicThread(Kernel& kernel, std::shared_ptr<Kernel::Task> task)
        : kernel_(kernel), task_(std::move(task)), thread_([t = task_] {
              for (;;) {
                  t->go.take();
                  if (t->quit) return;
                  t->period = t->cycle();
                  t->done.give();
                  if (t->period == 0) return;
              }
          }) {}
    ~SimPeriodicThread() override { join(); }
    void join() override {
        if (thread_.joinable()) thread_.join();
    }
    /** Acorda a tarefa pelo Kernel. */
    void wake() override { kernel_.wake(*task_); }

private:
    Kernel& kernel_;
    std::shared_ptr<Kernel::Task> task_;
    std::thread thread_;
};

} // namespace

/** Cria o Kernel. */
SimThreadAdapter::SimThreadAdapter() : kernel_(std::make_unique<Kernel>(*this)) {}

/** Destrutor padrao (o Kernel e destruido junto). */
SimThreadAdapter::~SimThreadAdapter() = default;

/** Cria uma SimThread; spec e ignorado. */
std::unique_ptr<IThread> SimThreadAdapter::createThread(const ThreadSpec&, std::function<void()> body) {
    return std::make_unique<SimThread>(std::move(body));
}

/** Registra a tarefa no Kernel e cria a SimPeriodicThread. */
std::unique_ptr<IThread> SimThreadAdapter::createPeriodicThread(const ThreadSpec& spec,
                                                                std::function<std::uint32_t()> cycle) {
    return std::make_unique<SimPeriodicThread>(*kernel_, kernel_->add(spec, std::move(cycle)));
}

/** Cria um SimMutex. */
std::unique_ptr<IMutex> SimThreadAdapter::createMutex() { return std::make_unique<SimMutex>(); }

/** Cria um SimSemaphore. */
std::unique_ptr<ISemaphore> SimThreadAdapter::createSemaphore() { return std::make_unique<SimSemaphore>(); }

/** Dorme a thread atual por ms milissegundos. */
void SimThreadAdapter::sleepMs(std::uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

/** Retorna o relogio monotonico em microssegundos. */
std::int64_t SimThreadAdapter::nowUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace pac
