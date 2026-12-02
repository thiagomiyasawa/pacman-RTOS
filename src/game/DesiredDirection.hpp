#pragma once
// Direcao pedida pelo jogador (inclinacao). Escrita pela thread de entrada, lida pela thread do Player.
// "Trava" no ultimo valor: soltar a inclinacao nao apaga o pedido (o Pac-Man faz a curva assim que der).
#include <atomic>

namespace pac {

/**
 * Direcao desejada, compartilhada entre a thread de entrada (escreve) e a do jogador (le).
 * Guardada de forma atomica em um unico inteiro, sem mutex.
 */
class DesiredDirection {
public:
    /**
     * Grava a direcao desejada.
     *
     * Parametro dx: componente horizontal (-1, 0 ou 1).
     * Parametro dy: componente vertical (-1, 0 ou 1).
     */
    void set(int dx, int dy) { packed_.store((dx + 1) * 3 + (dy + 1)); }
    /**
     * Le a direcao desejada atual.
     *
     * Parametro dx: recebe a componente horizontal.
     * Parametro dy: recebe a componente vertical.
     */
    void get(int& dx, int& dy) const {
        const int p = packed_.load();
        dx = p / 3 - 1;
        dy = p % 3 - 1;
    }

private:
    std::atomic<int> packed_{(-1 + 1) * 3 + (0 + 1)}; // comeca indo para a esquerda
};

} // namespace pac
