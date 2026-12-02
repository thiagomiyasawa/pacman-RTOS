#pragma once
// PORT de entrada: o hardware do jogo e um acelerometro (direcao) + 2 botoes.
// Qualquer fonte (acelerometro real, teclado simulado, etc.) implementa esta interface.
#include <functional>

namespace pac {

enum class Button { A, B };

// Chamado NO INSTANTE em que o botao e pressionado (borda de subida), pelo contexto do hardware:
// e a interrupcao externa (EXTI) do pino. Deve ser curto e nao bloquear (na placa e a propria ISR).
using ButtonCallback = std::function<void(Button)>;

struct InputSnapshot {
    // Inclinacao normalizada em [-1, 1]. X positivo = direita, Y positivo = para baixo (frente da placa).
    float tiltX{0.0f};
    float tiltY{0.0f};

    // Verdadeiro se o botao FOI PRESSIONADO desde o ultimo poll (borda de subida, nao nivel).
    bool buttonA{false}; // so no modo por varredura (sem callback)
    bool buttonB{false};

    bool quit{false}; // pedido de encerramento (fechar a janela no PC)
};

class IInputAdapter {
public:
    virtual ~IInputAdapter() = default;

    virtual bool initialize() = 0;
    virtual InputSnapshot poll() = 0; // le o estado atual das entradas

    // Registra a interrupcao dos botoes. Com callback registrado, os botoes NAO aparecem mais em poll()
    // (viram eventos assincronos); sem callback, continuam em poll() (modo por varredura).
    virtual void setButtonCallback(ButtonCallback cb) = 0;
    virtual void shutdown() = 0;
};

} // namespace pac
