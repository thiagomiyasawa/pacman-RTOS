#pragma once
// Fantasma de flanco (sprite 2): mira o ponto oposto ao perseguidor em relacao a 2 celulas a frente do jogador.
#include "threading/characters/GhostThread.hpp"

namespace pac {

class FlankThread final : public GhostThread {
public:
    static constexpr std::size_t kIndex = 3;

    /** Parametro game: jogo dono. Parametro random: fabrica de geradores aleatorios. */
    FlankThread(Game& game, IRandomAdapter& random) : GhostThread(game, kIndex, "Flank", 2, random) {}

protected:
    /** Alvo de perseguicao: reflexo do perseguidor em torno do ponto 2 celulas a frente do jogador. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto inferior direito. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
