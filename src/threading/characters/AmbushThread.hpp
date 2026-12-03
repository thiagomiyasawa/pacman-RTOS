#pragma once
// Fantasma emboscador (sprite 1): mira 4 celulas a frente do jogador.
#include "threading/characters/GhostThread.hpp"

namespace pac {

class AmbushThread final : public GhostThread {
public:
    static constexpr std::size_t kIndex = 2;

    /** Parametro game: jogo dono. Parametro random: fabrica de geradores aleatorios. */
    AmbushThread(Game& game, IRandomAdapter& random) : GhostThread(game, kIndex, "Ambush", 1, random) {}

protected:
    /** Alvo de perseguicao: 4 celulas a frente do jogador. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto superior esquerdo. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
