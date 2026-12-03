#include "threading/characters/FlankThread.hpp"

namespace pac {

/** Alvo: reflexo da posicao do perseguidor em torno do ponto 2 celulas a frente do jogador. */
void FlankThread::chaseTarget(const World& w, int& tx, int& ty) const {
    const int ax = w.player.x + 2 * w.player.dx;
    const int ay = w.player.y + 2 * w.player.dy;
    tx = 2 * ax - w.chaser.x;
    ty = 2 * ay - w.chaser.y;
}

/** Alvo: canto inferior direito (fora do mapa). */
void FlankThread::scatterTarget(const World&, int& tx, int& ty) const {
    tx = maze_->width() - 1;
    ty = maze_->height();
}

} // namespace pac
