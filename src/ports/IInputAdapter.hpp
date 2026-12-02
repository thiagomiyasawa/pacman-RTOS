#pragma once
// PORT de entrada: o hardware do jogo e um acelerometro (direcao) + 2 botoes.
// Qualquer fonte (acelerometro real, teclado simulado, etc.) implementa esta interface.
#include <functional>

namespace pac {

/** Botoes fisicos do jogo. */
enum class Button { A, B };

/**
 * Tipo da rotina chamada NO INSTANTE em que o botao e pressionado (borda de subida), pelo contexto
 * do hardware: e a interrupcao externa (EXTI) do pino. Deve ser curta e nao bloquear (na placa e a
 * propria ISR).
 * Parametro: o botao que foi pressionado.
 */
using ButtonCallback = std::function<void(Button)>;

/** Foto do estado das entradas, devolvida por IInputAdapter::poll(). */
struct InputSnapshot {
    // Inclinacao normalizada em [-1, 1]. X positivo = direita, Y positivo = para baixo (frente da placa).
    float tiltX{0.0f};
    float tiltY{0.0f};

    // Verdadeiro se o botao FOI PRESSIONADO desde o ultimo poll (borda de subida, nao nivel).
    bool buttonA{false}; // so no modo por varredura (sem callback)
    bool buttonB{false};

    bool quit{false}; // pedido de encerramento (fechar a janela no PC)
};

/** Interface de entrada: acelerometro (inclinacao) e botoes A/B. */
class IInputAdapter {
public:
    virtual ~IInputAdapter() = default;

    /**
     * Prepara a fonte de entrada.
     *
     * Retorno: true se esta pronta para uso.
     */
    virtual bool initialize() = 0;

    /**
     * Le o estado atual das entradas.
     *
     * Retorno: InputSnapshot com inclinacao, botoes pressionados desde o ultimo poll (apenas no
     * modo por varredura) e pedido de saida.
     */
    virtual InputSnapshot poll() = 0;

    /**
     * Registra a interrupcao dos botoes. Com callback registrado, os botoes NAO aparecem mais em
     * poll() (viram eventos assincronos); sem callback, continuam em poll() (modo por varredura).
     *
     * Parametro cb: rotina chamada a cada pressionamento; vazia para voltar ao modo por varredura.
     */
    virtual void setButtonCallback(ButtonCallback cb) = 0;

    /** Libera os recursos da fonte de entrada e remove o callback. */
    virtual void shutdown() = 0;
};

} // namespace pac
