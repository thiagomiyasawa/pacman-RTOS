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

class SimMutex final : public IMutex {
public:
    void lock() override { m_.lock(); }
    void unlock() override { m_.unlock(); }

private:
    std::mutex m_;
};

class SimSemaphore final : public ISemaphore {
public:
    void give() override {
        {
            std::lock_guard<std::mutex> lk(m_);
            ++count_;
        }
        cv_.notify_one();
    }
    void giveFromIsr() override { give(); }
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

// Thread simples: nao passa pelo Kernel.
class SimThread final : public IThread {
public:
    explicit SimThread(std::function<void()> body) : thread_(std::move(body)) {}
    ~SimThread() override { join(); }
    void join() override {
        if (thread_.joinable()) thread_.join();
    }
    void wake() override {}

private:
    std::thread thread_;
};

constexpr std::int64_t kNever = std::numeric_limits<std::int64_t>::max();

} // namespace

// ---------------------------------------------------------------------------------------------
// Kernel: a thread que simula o gerenciador de threads (escalonador) do RTOS.
// ---------------------------------------------------------------------------------------------
class SimThreadAdapter::Kernel {
public:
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

    explicit Kernel(SimThreadAdapter& owner) : owner_(owner), thread_([this] { run(); }) {}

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

    std::shared_ptr<Task> add(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) {
        auto t = std::make_shared<Task>();
        t->spec = spec;
        t->cycle = std::move(cycle);
        t->deadlineUs = owner_.nowUs(); // roda ja
        std::lock_guard<std::mutex> lk(m_);
        tasks_.push_back(t);
        return t;
    }

    void wake(Task& t) {
        std::lock_guard<std::mutex> lk(m_);
        if (t.finished) return;
        t.wakeRequested = true;
        if (t.sleepingForever) t.deadlineUs = owner_.nowUs();
    }

private:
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
class SimPeriodicThread final : public IThread {
public:
    using Kernel = SimThreadAdapter::Kernel;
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
    void wake() override { kernel_.wake(*task_); }

private:
    Kernel& kernel_;
    std::shared_ptr<Kernel::Task> task_;
    std::thread thread_;
};

} // namespace

SimThreadAdapter::SimThreadAdapter() : kernel_(std::make_unique<Kernel>(*this)) {}

SimThreadAdapter::~SimThreadAdapter() = default;

std::unique_ptr<IThread> SimThreadAdapter::createThread(const ThreadSpec&, std::function<void()> body) {
    return std::make_unique<SimThread>(std::move(body));
}

std::unique_ptr<IThread> SimThreadAdapter::createPeriodicThread(const ThreadSpec& spec,
                                                                std::function<std::uint32_t()> cycle) {
    return std::make_unique<SimPeriodicThread>(*kernel_, kernel_->add(spec, std::move(cycle)));
}

std::unique_ptr<IMutex> SimThreadAdapter::createMutex() { return std::make_unique<SimMutex>(); }

std::unique_ptr<ISemaphore> SimThreadAdapter::createSemaphore() { return std::make_unique<SimSemaphore>(); }

void SimThreadAdapter::sleepMs(std::uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

std::int64_t SimThreadAdapter::nowUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace pac
