#include "game/Player.hpp"

namespace pac {

/** Cria o jogador na posicao inicial (direcao inicial: esquerda) com a fonte de direcao dada. */
Player::Player(int startX, int startY, const DesiredDirection* input)
    : Entity(startX, startY, -1, 0), input_(input) {}

/** Le a direcao desejada, vira se livre, tenta andar no mapa e consome o item da celula de destino. */
Move Player::plan(const World&) {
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

} // namespace pac
