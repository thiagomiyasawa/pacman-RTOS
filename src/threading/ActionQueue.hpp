#pragma once
// Entrada (ISRs) -> jogo.
//   - EVENTOS (botoes, Quit): buffer circular de tamanho fixo escrito pelas ISRs e lido pela thread do jogo.
//     Sem alocacao dinamica (ISR nao pode usar o heap). Se encher, o evento NOVO e descartado.
//     O acesso e protegido por secao critica (interrupcoes mascaradas), nao por mutex: ISR nao bloqueia.
//   - DIRECAO (inclinacao): vai para um DesiredDirection que o proprio Player le (so o valor mais recente importa).
#include <array>
#include <cstddef>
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

    /** Capacidade do buffer circular de eventos. */
    static constexpr std::size_t kCapacity = 16;

    /**
     * Chamado pelas ISRs (ou por uma leitura do hardware). Nao aloca memoria.
     * Acoes de direcao (Up/Down/Left/Right) atualizam a direcao desejada; as demais
     * viram eventos gravados no buffer circular dentro de uma secao critica.
     *
     * Parametro a: acao de entrada lida.
     * Retorno: false se o evento foi descartado porque o buffer estava cheio.
     */
    bool push(InputAction a) {
        switch (a) {
            case InputAction::Up: direction_.set(0, -1); return true;
            case InputAction::Down: direction_.set(0, 1); return true;
            case InputAction::Left: direction_.set(-1, 0); return true;
            case InputAction::Right: direction_.set(1, 0); return true;
            default: break;
        }
        CriticalSection cs(irq_);
        if (count_ == kCapacity) return false; // cheio: descarta o evento novo
        buf_[(head_ + count_) % kCapacity] = a;
        ++count_;
        return true;
    }

    /**
     * Retira todos os eventos pendentes (botoes/Quit), esvaziando o buffer. A copia para o buffer local
     * e feita dentro da secao critica (sem alocar); o vector e montado depois, ja fora dela.
     *
     * Retorno: eventos pendentes, do mais antigo ao mais novo.
     */
    std::vector<InputAction> drainEvents() {
        std::array<InputAction, kCapacity> local;
        std::size_t n;
        {
            CriticalSection cs(irq_);
            n = count_;
            for (std::size_t i = 0; i < n; ++i) local[i] = buf_[(head_ + i) % kCapacity];
            head_ = 0;
            count_ = 0;
        }
        return std::vector<InputAction>(local.begin(), local.begin() + n);
    }

    /** Retorno: referencia a direcao desejada mais recente (lida pelo Player). */
    const DesiredDirection& direction() const { return direction_; }

private:
    IInterruptAdapter& irq_;
    DesiredDirection direction_;
    std::array<InputAction, kCapacity> buf_{}; // buffer circular de eventos
    std::size_t head_{0};                      // indice do evento mais antigo
    std::size_t count_{0};                     // eventos pendentes
};

} // namespace pac
