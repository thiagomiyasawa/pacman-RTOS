#pragma once
// Adapter de simulacao de interrupcoes no PC.
//   - O "hardware" (teclado simulando botoes/acelerometro, timers) chama raise(): marca a linha como
//     pendente, como o pino/timer faria. Pendencias da mesma linha se fundem (como no NVIC).
//   - Uma thread dedicada (o "NVIC") despacha as ISRs, a de maior prioridade primeiro, e sempre
//     fora de qualquer secao critica (enterCritical segura o despacho, como __disable_irq).
// Usa so o IThreadAdapter para threads/mutex/semaforo (portanto roda sobre a CPU simulada).
#include <array>
#include <atomic>
#include <memory>

#include "ports/IInterruptAdapter.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

class SimInterruptAdapter final : public IInterruptAdapter {
public:
    explicit SimInterruptAdapter(IThreadAdapter& threads);
    ~SimInterruptAdapter() override;

    // ---- lado do hardware simulado (so existe na simulacao) ----
    void raise(Irq irq); // a linha foi acionada; pode ser chamada de qualquer thread

    // ---- IInterruptAdapter ----
    void attach(Irq irq, int priority, IsrHandler handler) override;
    void enable(Irq irq) override;
    void disable(Irq irq) override;
    void startTimer(Irq irq, std::uint32_t periodUs) override;
    void stopTimer(Irq irq) override;
    void enterCritical() override;
    void exitCritical() override;
    bool inIsr() const override;

private:
    struct Line {
        IsrHandler handler;
        int priority{0};
        bool enabled{false};
        bool pending{false};
    };
    struct TimerState {
        std::atomic<bool> running{false};
        std::unique_ptr<IThread> thread;
    };

    static constexpr int kLines = static_cast<int>(Irq::Count);

    void dispatchLoop();

    IThreadAdapter& threads_;
    std::unique_ptr<IMutex> state_;      // protege lines_
    std::unique_ptr<IMutex> critical_;   // "interrupcoes mascaradas"
    std::unique_ptr<ISemaphore> wake_;   // acorda o despachante
    std::array<Line, kLines> lines_{};
    std::array<TimerState, kLines> timers_;
    std::atomic<bool> stop_{false};
    std::unique_ptr<IThread> dispatcher_; // por ultimo
};

} // namespace pac
