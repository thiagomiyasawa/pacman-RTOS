#include "game/Entity.hpp"

namespace pac {

Entity::Entity(int sx, int sy, int sdx, int sdy)
    : x_(sx), y_(sy), px_(sx), py_(sy), dx_(sdx), dy_(sdy),
      startX_(sx), startY_(sy), startDx_(sdx), startDy_(sdy) {}

void Entity::reset() {
    x_ = px_ = startX_;
    y_ = py_ = startY_;
    dx_ = startDx_;
    dy_ = startDy_;
}

void Entity::moveDir(int d, int mazeWidth) {
    dx_ = kDX[d];
    dy_ = kDY[d];
    x_ = (x_ + dx_ + mazeWidth) % mazeWidth;
    y_ += dy_;
}

DrawInfo Entity::drawInfo() const {
    DrawInfo info;
    info.x = x_;
    info.y = y_;
    info.prevX = px_;
    info.prevY = py_;
    info.dx = dx_;
    info.dy = dy_;
    describe(info);
    return info;
}

} // namespace pac
