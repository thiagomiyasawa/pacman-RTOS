#include "threading/characters/PlayerThread.hpp"

#include "game/Game.hpp"

namespace pac {

/** Le a direcao desejada, vira se livre, tenta andar no mapa e consome o item da celula de destino. */
Move PlayerThread::plan(const World&) {
    Move m;
    int ndx = dx_, ndy = dy_;
    int wantDx = dx_, wantDy = dy_;
    if (input_) input_->get(wantDx, wantDy); // le a direcao direto da entrada
    // vira assim que a direcao desejada estiver livre
    if (maze_->passable(x_ + wantDx, y_ + wantDy, false)) {
        ndx = wantDx;
        ndy = wantDy;
        m.setDir = true;
        m.newDx = ndx;
        m.newDy = ndy;
    }
    const int d = dirIndex(ndx, ndy);
    // o jogador altera o mapa compartilhado: se move nele e come o que estiver na celula de destino
    if (d >= 0 && stepInMaze(d, false)) {
        m.dir = d;
        m.ate = maze_->consume(x_ + ndx, y_ + ndy);
    }
    return m;
}

void PlayerThread::afterMove(const Move& m) {
    Game& g = game();
    switch (m.ate) {
        case '.': g.addScore(10); break;
        case 'o': g.addScore(50); g.powerUp(); break;
        default: break;
    }
    ++g.tick_;
}

void PlayerThread::afterCollisions() {
    Game& g = game();
    if (g.frightTimer_ > 0) {
        if (--g.frightTimer_ == 0)
            for (auto& gh : g.ghosts_) gh->clearFright();
    } else if (--g.modeTimer_ <= 0) {
        g.scatter_ = !g.scatter_;
        g.modeTimer_ = g.scatter_ ? g.diff_.scatterTicks : g.diff_.chaseTicks;
        for (auto& gh : g.ghosts_) gh->reverse();
    }
}

} // namespace pac
