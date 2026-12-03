#include "threading/characters/AmbushThread.hpp"

namespace pac {

/** Alvo: 4 celulas a frente do jogador. */
void AmbushThread::chaseTarget(const World& w, int& tx, int& ty) const {
    tx = w.player.x + 4 * w.player.dx;
    ty = w.player.y + 4 * w.player.dy;
}

/** Alvo: canto superior esquerdo (fora do mapa). */
void AmbushThread::scatterTarget(const World&, int& tx, int& ty) const {
    tx = 2;
    ty = -2;
}

} // namespace pac
