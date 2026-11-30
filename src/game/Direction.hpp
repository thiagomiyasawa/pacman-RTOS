#pragma once

namespace pac {

// Indices de direcao: 0 = cima, 1 = esquerda, 2 = baixo, 3 = direita
inline constexpr int kDX[4] = {0, -1, 0, 1};
inline constexpr int kDY[4] = {-1, 0, 1, 0};
inline constexpr const char* kDirName[4] = {"up", "left", "down", "right"};

inline int dirIndex(int dx, int dy) {
    for (int d = 0; d < 4; ++d)
        if (kDX[d] == dx && kDY[d] == dy) return d;
    return 1;
}

} // namespace pac
