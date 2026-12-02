#pragma once
// Gerenciador de entrada: traduz o hardware (acelerometro + 2 botoes, via PORT)
// em acoes do jogo. Nunca depende de uma biblioteca concreta.
#include <memory>
#include <vector>

#include "ports/IInputAdapter.hpp"

namespace pac {

// Acoes de jogo geradas a partir do hardware.
enum class InputAction {
    Up, Down, Left, Right, // inclinacao alem da zona morta (repetida a cada poll enquanto inclinado)
    ButtonA,               // navegar para a proxima opcao / pausar durante a partida
    ButtonB,               // selecionar / confirmar
    Quit
};

/**
 * Traduz o snapshot do hardware (IInputAdapter) em uma lista de InputAction.
 */
class InputManager {
public:
    /**
     * Construtor.
     * Parametro port: adapter de entrada (o gerenciador assume a posse).
     * Parametro deadzone: inclinacao minima (em modulo) para gerar direcao.
     */
    explicit InputManager(std::unique_ptr<IInputAdapter> port, float deadzone = 0.35f);

    /**
     * Inicializa o adapter de entrada.
     * Retorno: true se inicializou (false se nao ha adapter).
     */
    bool init();
    /**
     * Encerra o adapter de entrada.
     */
    void shutdown();

    /**
     * Le o hardware e gera as acoes do momento: Quit, botoes A/B e, se a inclinacao passar da zona morta,
     * uma direcao (eixo dominante).
     * Retorno: acoes ativas neste poll (pode ser vazio).
     */
    std::vector<InputAction> poll();

    // Interrupcao dos botoes (ver IInputAdapter): o callback roda no instante da pressao.
    /**
     * Registra o callback chamado na pressao dos botoes.
     * Parametro cb: funcao a chamar (roda na thread/contexto da interrupcao).
     */
    void onButton(ButtonCallback cb);

private:
    std::unique_ptr<IInputAdapter> port_;
    float deadzone_;
};

} // namespace pac
