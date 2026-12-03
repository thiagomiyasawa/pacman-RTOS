#include "threading/characters/ChaserThread.hpp"

namespace pac {

/** Alvo: a celula do jogador. */
void ChaserThread::chaseTarget(const World& w, int& tx, int& ty) const {
    tx = w.player.x;
    ty = w.player.y;
}

/** Alvo: canto superior direito (fora do mapa). */
void ChaserThread::scatterTarget(const World&, int& tx, int& ty) const {
    tx = maze_->width() - 3;
    ty = -2;
}

} // namespace pac
