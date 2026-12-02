#pragma once

namespace pac {

// Indices de direcao: 0 = cima, 1 = esquerda, 2 = baixo, 3 = direita
inline constexpr int kDX[4] = {0, -1, 0, 1};
inline constexpr int kDY[4] = {-1, 0, 1, 0};
inline constexpr const char* kDirName[4] = {"up", "left", "down", "right"};

/**
 * Converte um vetor de direcao no indice correspondente em kDX/kDY.
 *
 * Parametro dx: componente horizontal (-1, 0 ou 1).
 * Parametro dy: componente vertical (-1, 0 ou 1).
 * Retorno: indice 0..3; devolve 1 (esquerda) se o vetor nao for uma das 4 direcoes.
 */
inline int dirIndex(int dx, int dy) {
    for (int d = 0; d < 4; ++d)
        if (kDX[d] == dx && kDY[d] == dy) return d;
    return 1;
}

} // namespace pac
