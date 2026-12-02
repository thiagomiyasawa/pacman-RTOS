#pragma once
// Entrada (ISRs) -> jogo.
//   - EVENTOS (botoes, Quit): fila escrita pelas ISRs e lida pela thread do jogo; nenhum se perde.
//     O acesso e protegido por secao critica (interrupcoes mascaradas), nao por mutex: ISR nao bloqueia.
//   - DIRECAO (inclinacao): vai para um DesiredDirection que o proprio Player le (so o valor mais recente importa).
#include <utility>
#include <vector>

#include "game/DesiredDirection.hpp"
#include "input/InputManager.hpp"
#include "ports/IInterruptAdapter.hpp"
#include "threading/Critical.hpp"

namespace pac {

/** Ponte entre ISRs e o jogo: fila de eventos (botoes/Quit) e ultima direcao pedida. */
class ActionQueue {
public:
    /**
     * Construtor.
     *
     * Parametro irq: adapter de interrupcoes usado para as secoes criticas.
     */
    explicit ActionQueue(IInterruptAdapter& irq) : irq_(irq) {}

    /**
     * Chamado pelas ISRs (ou por uma leitura do hardware).
     * Acoes de direcao (Up/Down/Left/Right) atualizam a direcao desejada; as demais
     * viram eventos enfileirados dentro de uma secao critica.
     *
     * Parametro actions: acoes de entrada lidas.
     */
    void push(const std::vector<InputAction>& actions) {
        std::vector<InputAction> events;
        for (InputAction a : actions) {
            switch (a) {
                case InputAction::Up: direction_.set(0, -1); break;
                case InputAction::Down: direction_.set(0, 1); break;
                case InputAction::Left: direction_.set(-1, 0); break;
                case InputAction::Right: direction_.set(1, 0); break;
                default: events.push_back(a); break;
            }
        }
        if (events.empty()) return;
        CriticalSection cs(irq_);
        events_.insert(events_.end(), events.begin(), events.end());
    }

    /**
     * Retira todos os eventos pendentes (botoes/Quit), esvaziando a fila, dentro de secao critica.
     *
     * Retorno: eventos pendentes, do mais antigo ao mais novo.
     */
    std::vector<InputAction> drainEvents() {
        CriticalSection cs(irq_);
        return std::exchange(events_, {});
    }

    /** Retorno: referencia a direcao desejada mais recente (lida pelo Player). */
    const DesiredDirection& direction() const { return direction_; }

private:
    IInterruptAdapter& irq_;
    DesiredDirection direction_;
    std::vector<InputAction> events_;
};

} // namespace pac
