#pragma once
// PORT de interrupcoes: as fontes de hardware do jogo e como o software reage a elas.
//   - PC (simulacao):  adapters/SimInterruptAdapter -> uma thread "NVIC" despacha as ISRs por prioridade
//   - Black Pill:      adapters/ (a escrever) -> EXTI dos botoes, TIMx do tick, pino INT do acelerometro
//
// Regras de uma ISR (valem na placa; a simulacao as imita):
//   - curta e NAO bloqueante: nada de mutex/semaforo com espera, sleep, new/malloc;
//   - para acordar uma thread use ISemaphore::giveFromIsr();
//   - dados compartilhados com tarefas: atomicos ou CriticalSection (que mascara as interrupcoes).
#include <cstdint>
#include <functional>

namespace pac {

/** Linhas de interrupcao do jogo. */
enum class Irq {
    Timer,   // tick periodico (acorda o loop do jogo)
    ButtonA, // botao A (borda de subida)
    ButtonB, // botao B
    Accel,   // acelerometro: dado novo / inclinacao mudou
    Quit,    // pedido de encerramento (fechar a janela no PC)
    Count    // sentinela: quantidade de linhas (nao e uma linha real)
};

/** Rotina de servico de interrupcao (ISR): sem parametros e sem retorno. */
using IsrHandler = std::function<void()>;

/** Interface de interrupcoes: associacao de ISRs, timers de hardware e secao critica. */
class IInterruptAdapter {
public:
    virtual ~IInterruptAdapter() = default;

    /**
     * Associa uma rotina a uma linha de interrupcao.
     *
     * Parametro irq: linha a configurar.
     * Parametro priority: maior = mais urgente (roda antes se varias estiverem pendentes).
     * Parametro handler: ISR a executar quando a linha disparar.
     */
    virtual void attach(Irq irq, int priority, IsrHandler handler) = 0;

    /**
     * Habilita (desmascara) uma linha.
     *
     * Parametro irq: linha a habilitar.
     */
    virtual void enable(Irq irq) = 0;

    /**
     * Desabilita (mascara) uma linha; eventos pendentes sao descartados.
     *
     * Parametro irq: linha a desabilitar.
     */
    virtual void disable(Irq irq) = 0;

    /**
     * Configura e inicia um timer de hardware que dispara a linha periodicamente.
     *
     * Parametro irq: linha disparada pelo timer.
     * Parametro periodUs: periodo em microssegundos.
     */
    virtual void startTimer(Irq irq, std::uint32_t periodUs) = 0;

    /**
     * Para o timer de hardware associado a uma linha.
     *
     * Parametro irq: linha cujo timer sera parado.
     */
    virtual void stopTimer(Irq irq) = 0;

    /**
     * Entra em secao critica: nenhuma ISR roda enquanto estiver ativa (na placa: __disable_irq /
     * taskENTER_CRITICAL). Aninhavel. Dentro de uma ISR nao faz nada.
     */
    virtual void enterCritical() = 0;

    /** Sai da secao critica aberta por enterCritical (uma chamada por entrada). */
    virtual void exitCritical() = 0;

    /** Retorno: true se a thread atual esta executando dentro de uma ISR. */
    virtual bool inIsr() const = 0;
};

} // namespace pac
