#pragma once
// Texturas dos sprites, criadas a partir dos dados embutidos no executavel.
#include <array>

#include "ports/IGraphicsAdapter.hpp"

namespace pac {

class GraphicsManager;

struct Sprites {
    std::array<TextureId, 4> player{};                                 // 1 = fechado ... 4 = boca aberta
    std::array<TextureId, 12> death{};
    std::array<std::array<std::array<TextureId, 2>, 4>, 4> ghost{};    // [fantasma][cima,esq,baixo,dir][frame]
    std::array<TextureId, 3> scared{};                                 // 1,2 azul; 3 branco (piscando)
    std::array<TextureId, 4> eyes{};                                   // cima,esq,baixo,dir
};

// Cria as texturas via port. Devolve false se algum sprite faltar.
bool loadSprites(IGraphicsAdapter& port, Sprites& out);

} // namespace pac
