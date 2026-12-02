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

enum class Irq {
    Timer,   // tick periodico (acorda o loop do jogo)
    ButtonA, // botao A (borda de subida)
    ButtonB, // botao B
    Accel,   // acelerometro: dado novo / inclinacao mudou
    Quit,    // pedido de encerramento (fechar a janela no PC)
    Count
};

using IsrHandler = std::function<void()>;

class IInterruptAdapter {
public:
    virtual ~IInterruptAdapter() = default;

    // Associa a rotina `handler` a uma linha. priority: maior = mais urgente (roda antes se varias pendentes).
    virtual void attach(Irq irq, int priority, IsrHandler handler) = 0;
    virtual void enable(Irq irq) = 0;
    virtual void disable(Irq irq) = 0;

    // Configura/para um timer de hardware que dispara `irq` a cada `periodUs`.
    virtual void startTimer(Irq irq, std::uint32_t periodUs) = 0;
    virtual void stopTimer(Irq irq) = 0;

    // Secao critica: nenhuma ISR roda enquanto estiver ativa (na placa: __disable_irq / taskENTER_CRITICAL).
    // Aninhavel. Dentro de uma ISR nao faz nada.
    virtual void enterCritical() = 0;
    virtual void exitCritical() = 0;

    virtual bool inIsr() const = 0; // a thread atual esta dentro de uma ISR?
};

} // namespace pac
