#include "graphics/SpriteSheet.hpp"

#include <cstdio>
#include <string>

#include "assets/SpriteData.hpp"

namespace pac {

/**
 * Carrega jogador, animacao de morte, fantasmas (4 cores x 4 direcoes x 2 quadros), assustados e olhos.
 * Sprites ausentes geram mensagem em stderr e fazem o retorno ser false.
 */
bool loadSprites(IGraphicsAdapter& port, Sprites& s) {
    static const char* const kDir[4] = {"up", "left", "down", "right"};
    static const char* const kGhost[4] = {"blinky", "pinky", "inky", "clyde"};

    bool ok = true;
    // nomes sem extensao, ex.: "player_images/1" (tabela gerada no build)
    // Busca o sprite pelo nome e cria a textura; devolve o id, ou -1 (e marca ok=false) se faltar.
    auto load = [&](const std::string& name) {
        const SpriteData* d = findSprite(name.c_str());
        const TextureId id = d ? port.createTexture(d->w, d->h, d->rgba) : -1;
        if (id < 0) {
            std::fprintf(stderr, "sprite ausente/invalido: %s\n", name.c_str());
            ok = false;
        }
        return id;
    };

    for (int i = 0; i < 4; ++i) s.player[i] = load("player_images/" + std::to_string(i + 1));
    for (int i = 0; i < 12; ++i) s.death[i] = load("player_images/death_animation/" + std::to_string(i + 1));
    for (int g = 0; g < 4; ++g)
        for (int d = 0; d < 4; ++d)
            for (int f = 0; f < 2; ++f)
                s.ghost[g][d][f] =
                    load(std::string("ghost_images/") + kGhost[g] + "/" + kDir[d] + std::to_string(f + 1));
    for (int i = 0; i < 3; ++i) s.scared[i] = load("ghost_images/scared_" + std::to_string(i + 1));
    for (int d = 0; d < 4; ++d) s.eyes[d] = load(std::string("ghost_images/eaten/eyes_") + kDir[d]);
    return ok;
}

} // namespace pac
