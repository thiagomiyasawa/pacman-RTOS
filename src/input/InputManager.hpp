#pragma once
// Gerenciador de entrada: traduz o hardware (acelerometro + 2 botoes, via PORT)
// em acoes do jogo. Nunca depende de uma biblioteca concreta.
#include <memory>
#include <vector>

#include "ports/IInputAdapter.hpp"

namespace pac {

enum class InputAction {
    Up, Down, Left, Right, // inclinacao alem da zona morta (repetida a cada poll enquanto inclinado)
    ButtonA,               // navegar para a proxima opcao / pausar durante a partida
    ButtonB,               // selecionar / confirmar
    Quit
};

class InputManager {
public:
    explicit InputManager(std::unique_ptr<IInputAdapter> port, float deadzone = 0.35f);

    bool init();
    void shutdown();

    std::vector<InputAction> poll();

    // Interrupcao dos botoes (ver IInputAdapter): o callback roda no instante da pressao.
    void onButton(ButtonCallback cb);

private:
    std::unique_ptr<IInputAdapter> port_;
    float deadzone_;
};

} // namespace pac
