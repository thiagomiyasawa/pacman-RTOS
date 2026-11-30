#pragma once
// ADAPTER de entrada para PC: simula o acelerometro e os 2 botoes com o teclado.
//   Inclinacao: setas ou WASD     Botao A: Z     Botao B: X     Sair: Esc / fechar janela
// (Troque por outro adapter para ler o acelerometro e os botoes reais.)
#include "ports/IInputAdapter.hpp"

namespace pac {

class SDL2InputAdapter final : public IInputAdapter {
public:
    bool initialize() override { return true; } // o subsistema de video/eventos e iniciado pelo adapter grafico
    InputSnapshot poll() override;
    void shutdown() override {}
};

} // namespace pac
