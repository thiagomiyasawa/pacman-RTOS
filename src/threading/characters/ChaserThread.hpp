#pragma once
// Fantasma perseguidor (sprite 0): persegue diretamente o jogador.
#include "threading/characters/GhostThread.hpp"

namespace pac {

class ChaserThread final : public GhostThread {
public:
    static constexpr std::size_t kIndex = 1;

    /** Parametro game: jogo dono. Parametro random: fabrica de geradores aleatorios. */
    ChaserThread(Game& game, IRandomAdapter& random) : GhostThread(game, kIndex, "Chaser", 0, random) {}

protected:
    /** Alvo de perseguicao: a propria celula do jogador. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto superior direito. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
