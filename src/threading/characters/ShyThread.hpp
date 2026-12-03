#pragma once
// Fantasma timido (sprite 3): persegue de longe, mas foge para o canto quando chega perto.
#include "threading/characters/GhostThread.hpp"

namespace pac {

class ShyThread final : public GhostThread {
public:
    static constexpr std::size_t kIndex = 4;

    /** Parametro game: jogo dono. Parametro random: fabrica de geradores aleatorios. */
    ShyThread(Game& game, IRandomAdapter& random) : GhostThread(game, kIndex, "Shy", 3, random) {}

protected:
    /** Alvo de perseguicao: o jogador se estiver longe (distancia > 8 celulas); senao o canto de dispersao. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto inferior esquerdo. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
