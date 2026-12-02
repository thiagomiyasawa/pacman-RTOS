#include "adapters/SimInterruptAdapter.hpp"

#include <algorithm>
#include <mutex>

#include "threading/Priorities.hpp"

namespace pac {

namespace {
thread_local bool tlsInIsr = false;     // true so na thread do despachante, durante uma ISR
thread_local int tlsCriticalDepth = 0;  // aninhamento de secoes criticas da thread atual
} // namespace

/** Cria os mutexes/semaforo e dispara a thread despachante (prioridade prio::Isr). */
SimInterruptAdapter::SimInterruptAdapter(IThreadAdapter& threads)
    : threads_(threads), state_(threads.createMutex()), critical_(threads.createMutex()),
      wake_(threads.createSemaphore()),
      dispatcher_(threads.createThread({"IRQ", prio::Isr}, [this] { dispatchLoop(); })) {}

/** Para todos os timers, sinaliza parada e espera o despachante terminar. */
SimInterruptAdapter::~SimInterruptAdapter() {
    for (int i = 0; i < kLines; ++i) stopTimer(static_cast<Irq>(i));
    stop_ = true;
    wake_->give();
    dispatcher_->join();
}

/** Marca a linha como pendente (se habilitada e com handler) e acorda o despachante. */
void SimInterruptAdapter::raise(Irq irq) {
    {
        std::lock_guard<IMutex> lk(*state_);
        Line& l = lines_[static_cast<int>(irq)];
        if (!l.enabled || !l.handler) return; // linha mascarada: o evento se perde
        l.pending = true;                     // ja pendente: funde
    }
    wake_->give();
}

/** Guarda handler e prioridade da linha. */
void SimInterruptAdapter::attach(Irq irq, int priority, IsrHandler handler) {
    std::lock_guard<IMutex> lk(*state_);
    Line& l = lines_[static_cast<int>(irq)];
    l.handler = std::move(handler);
    l.priority = priority;
}

/** Marca a linha como habilitada. */
void SimInterruptAdapter::enable(Irq irq) {
    std::lock_guard<IMutex> lk(*state_);
    lines_[static_cast<int>(irq)].enabled = true;
}

/** Marca a linha como desabilitada e limpa a pendencia. */
void SimInterruptAdapter::disable(Irq irq) {
    std::lock_guard<IMutex> lk(*state_);
    Line& l = lines_[static_cast<int>(irq)];
    l.enabled = false;
    l.pending = false;
}

/** Cria a thread do timer: dorme `periodUs` (min. 1 ms) e chama raise() enquanto running. */
void SimInterruptAdapter::startTimer(Irq irq, std::uint32_t periodUs) {
    TimerState& t = timers_[static_cast<int>(irq)];
    if (t.running.exchange(true)) return;
    enable(irq);
    const std::uint32_t ms = std::max<std::uint32_t>(1, periodUs / 1000); // granularidade de 1 ms
    t.thread = threads_.createThread({"Timer", 0}, [this, irq, ms, &t] { // hardware: nao disputa a CPU
        while (t.running.load()) {
            threads_.sleepMs(ms);
            if (t.running.load()) raise(irq);
        }
    });
}

/** Desliga a flag running e junta a thread do timer. */
void SimInterruptAdapter::stopTimer(Irq irq) {
    TimerState& t = timers_[static_cast<int>(irq)];
    t.running = false;
    if (t.thread) {
        t.thread->join();
        t.thread.reset();
    }
}

/** Trava critical_ apenas na entrada de nivel 0 (contador por thread); ignora dentro de ISR. */
void SimInterruptAdapter::enterCritical() {
    if (tlsInIsr) return; // dentro de uma ISR as interrupcoes ja estao mascaradas
    if (tlsCriticalDepth++ == 0) critical_->lock();
}

/** Destrava critical_ ao sair do nivel 0; ignora dentro de ISR. */
void SimInterruptAdapter::exitCritical() {
    if (tlsInIsr) return;
    if (--tlsCriticalDepth == 0) critical_->unlock();
}

/** Retorna a flag thread_local tlsInIsr. */
bool SimInterruptAdapter::inIsr() const { return tlsInIsr; }

/**
 * Loop do despachante: escolhe a linha pendente e habilitada de maior prioridade, copia o handler
 * sob state_, espera secoes criticas de tarefas (critical_) e executa a ISR.
 */
// "NVIC": enquanto houver linhas pendentes, roda a de maior prioridade (fora de secao critica de tarefas).
void SimInterruptAdapter::dispatchLoop() {
    for (;;) {
        wake_->take();
        for (;;) {
            if (stop_.load()) return;
            IsrHandler handler;
            {
                std::lock_guard<IMutex> lk(*state_);
                Line* best = nullptr;
                for (Line& l : lines_)
                    if (l.pending && l.enabled && (!best || l.priority > best->priority)) best = &l;
                if (!best) break;
                best->pending = false;
                handler = best->handler;
            }
            critical_->lock(); // espera uma secao critica de tarefa terminar
            tlsInIsr = true;
            handler();
            tlsInIsr = false;
            critical_->unlock();
        }
    }
}

} // namespace pac
