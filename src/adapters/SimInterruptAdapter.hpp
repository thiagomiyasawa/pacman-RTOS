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

/**
 * Implementacao de IInterruptAdapter para PC: linhas pendentes sao despachadas por uma thread
 * "NVIC" simulada; timers de hardware sao threads que chamam raise().
 */
class SimInterruptAdapter final : public IInterruptAdapter {
public:
    /**
     * Construtor: cria mutexes, semaforo e a thread despachante.
     * Parametro threads: adapter de threads usado para criar todos os primitivos (deve viver mais que este objeto).
     */
    explicit SimInterruptAdapter(IThreadAdapter& threads);
    /** Destrutor: para os timers e encerra a thread despachante. */
    ~SimInterruptAdapter() override;

    // ---- lado do hardware simulado (so existe na simulacao) ----
    /**
     * Sinaliza que a linha foi acionada (lado do hardware simulado). Se a linha estiver mascarada ou
     * sem handler o evento se perde; se ja estiver pendente, funde.
     * Parametro irq: linha acionada. Pode ser chamada de qualquer thread.
     */
    void raise(Irq irq); // a linha foi acionada; pode ser chamada de qualquer thread

    // ---- IInterruptAdapter ----
    /**
     * Associa handler e prioridade a uma linha.
     * Parametro irq: linha. Parametro priority: maior = mais urgente. Parametro handler: ISR.
     */
    void attach(Irq irq, int priority, IsrHandler handler) override;
    /**
     * Habilita a linha.
     * Parametro irq: linha.
     */
    void enable(Irq irq) override;
    /**
     * Desabilita a linha e descarta pendencia.
     * Parametro irq: linha.
     */
    void disable(Irq irq) override;
    /**
     * Inicia uma thread de timer que chama raise(irq) a cada periodo (granularidade minima de 1 ms) e
     * habilita a linha. Nao faz nada se o timer ja esta rodando.
     * Parametro irq: linha disparada. Parametro periodUs: periodo em microssegundos.
     */
    void startTimer(Irq irq, std::uint32_t periodUs) override;
    /**
     * Para o timer da linha e espera sua thread terminar.
     * Parametro irq: linha.
     */
    void stopTimer(Irq irq) override;
    /** Entra em secao critica (aninhavel por thread): segura o despacho de ISRs. Dentro de ISR nao faz nada. */
    void enterCritical() override;
    /** Sai de uma secao critica; ao fechar o ultimo nivel libera o despacho de ISRs. */
    void exitCritical() override;
    /** Retorno: true se a thread atual e o despachante executando uma ISR. */
    bool inIsr() const override;

private:
    /** Estado de uma linha de interrupcao: handler, prioridade, habilitada e pendente. */
    struct Line {
        IsrHandler handler;
        int priority{0};
        bool enabled{false};
        bool pending{false};
    };
    /** Estado do timer simulado de uma linha: flag de execucao e a thread que o gera. */
    struct TimerState {
        std::atomic<bool> running{false};
        std::unique_ptr<IThread> thread;
    };

    static constexpr int kLines = static_cast<int>(Irq::Count);

    /**
     * Corpo da thread "NVIC": espera o semaforo e executa as ISRs pendentes, da maior prioridade para a
     * menor, ate esvaziar ou ate stop_.
     */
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
