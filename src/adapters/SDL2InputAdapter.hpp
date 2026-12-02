#pragma once
// ADAPTER de entrada para PC: simula o acelerometro e os 2 botoes com o teclado.
//   Inclinacao: setas ou WASD     Botao A: Z     Botao B: X     Sair: Esc / fechar janela
// (Troque por outro adapter para ler o acelerometro e os botoes reais.)
#include <atomic>

#include "ports/IInputAdapter.hpp"

union SDL_Event; // declaracao antecipada: o header do SDL so entra no .cpp

namespace pac {

class SDL2InputAdapter final : public IInputAdapter {
public:
    bool initialize() override { return true; } // o subsistema de video/eventos e iniciado pelo adapter grafico
    InputSnapshot poll() override;
    void shutdown() override;

    // Interrupcao dos botoes: SDL_AddEventWatch chama o callback assim que o evento de tecla e gerado
    // (na thread que bombeia os eventos), sem esperar o proximo poll() -- como um pino EXTI.
    void setButtonCallback(ButtonCallback cb) override;

private:
    static int onEvent(void* self, SDL_Event* e);

    ButtonCallback callback_;
    std::atomic<bool> interrupt_{false}; // true = botoes por interrupcao (fora do poll)
    bool watching_{false};
};

} // namespace pac
