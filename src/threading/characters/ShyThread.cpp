#include "threading/characters/ShyThread.hpp"

namespace pac {

/** Alvo: o jogador se a distancia for maior que 8 celulas (64 ao quadrado); senao o canto de dispersao. */
void ShyThread::chaseTarget(const World& w, int& tx, int& ty) const {
    const int ddx = x_ - w.player.x, ddy = y_ - w.player.y;
    if (ddx * ddx + ddy * ddy > 64) {
        tx = w.player.x;
        ty = w.player.y;
    } else {
        scatterTarget(w, tx, ty);
    }
}

/** Alvo: canto inferior esquerdo (fora do mapa). */
void ShyThread::scatterTarget(const World&, int& tx, int& ty) const {
    tx = 0;
    ty = maze_->height();
}

} // namespace pac
