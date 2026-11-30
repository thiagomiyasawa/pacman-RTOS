#include "game/Player.hpp"

namespace pac {

Player::Player(int startX, int startY) : Entity(startX, startY, -1, 0) {}

void Player::reset() {
    Entity::reset();
    wantDx_ = -1;
    wantDy_ = 0;
    eaten_ = 0;
}

void Player::update(World& w) {
    beginStep();
    // vira assim que a direcao desejada estiver livre
    if (w.maze.passable(x_ + wantDx_, y_ + wantDy_, false)) {
        dx_ = wantDx_;
        dy_ = wantDy_;
    }
    if (w.maze.passable(x_ + dx_, y_ + dy_, false)) moveDir(dirIndex(dx_, dy_), w.maze.width());
    eaten_ = w.maze.consume(x_, y_);
}

} // namespace pac
