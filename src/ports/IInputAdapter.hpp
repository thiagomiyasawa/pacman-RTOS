#pragma once
// PORT de entrada: o hardware do jogo e um acelerometro (direcao) + 2 botoes.
// Qualquer fonte (acelerometro real, teclado simulado, etc.) implementa esta interface.
namespace pac {

struct InputSnapshot {
    // Inclinacao normalizada em [-1, 1]. X positivo = direita, Y positivo = para baixo (frente da placa).
    float tiltX{0.0f};
    float tiltY{0.0f};

    // Verdadeiro se o botao FOI PRESSIONADO desde o ultimo poll (borda de subida, nao nivel).
    bool buttonA{false};
    bool buttonB{false};

    bool quit{false}; // pedido de encerramento (fechar a janela no PC)
};

class IInputAdapter {
public:
    virtual ~IInputAdapter() = default;

    virtual bool initialize() = 0;
    virtual InputSnapshot poll() = 0; // le o estado atual das entradas
    virtual void shutdown() = 0;
};

} // namespace pac
