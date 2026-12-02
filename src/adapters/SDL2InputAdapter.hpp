#pragma once
// ADAPTER de entrada para PC: simula o acelerometro e os 2 botoes com o teclado.
//   Inclinacao: setas ou WASD     Botao A: Z     Botao B: X     Sair: Esc / fechar janela
// (Troque por outro adapter para ler o acelerometro e os botoes reais.)
#include <atomic>

#include "ports/IInputAdapter.hpp"

union SDL_Event; // declaracao antecipada: o header do SDL so entra no .cpp

namespace pac {

/** Adapter de entrada para PC: implementa IInputAdapter lendo o teclado via SDL2. */
class SDL2InputAdapter final : public IInputAdapter {
public:
    /**
     * Nada a fazer: o SDL e iniciado pelo adapter grafico.
     * Retorno: sempre true.
     */
    bool initialize() override { return true; } // o subsistema de video/eventos e iniciado pelo adapter grafico
    /**
     * Esvazia a fila de eventos do SDL e le o estado do teclado.
     * Retorno: InputSnapshot com tilt (setas/WASD), botoes Z/X (so se nao houver callback) e quit
     * (fechar janela ou Esc).
     */
    InputSnapshot poll() override;
    /** Remove o watch de eventos (se ativo) e volta ao modo por varredura. */
    void shutdown() override;

    // Interrupcao dos botoes: SDL_AddEventWatch chama o callback assim que o evento de tecla e gerado
    // (na thread que bombeia os eventos), sem esperar o proximo poll() -- como um pino EXTI.
    void setButtonCallback(ButtonCallback cb) override;

private:
    /**
     * Filtro de eventos do SDL (SDL_EventFilter) que simula a interrupcao dos botoes.
     * Parametro self: ponteiro para o SDL2InputAdapter. Parametro e: evento recebido.
     * Retorno: sempre 0 (o evento nao e descartado da fila).
     */
    static int onEvent(void* self, SDL_Event* e);

    /** Rotina chamada nos pressionamentos de Z (botao A) e X (botao B). */
    ButtonCallback callback_;
    std::atomic<bool> interrupt_{false}; // true = botoes por interrupcao (fora do poll)
    bool watching_{false};
};

} // namespace pac
