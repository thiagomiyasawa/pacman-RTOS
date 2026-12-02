#include "game/Entity.hpp"

namespace pac {

Entity::Entity(int sx, int sy, int sdx, int sdy)
    : x_(sx), y_(sy), px_(sx), py_(sy), ox_(sx), oy_(sy), dx_(sdx), dy_(sdy),
      startX_(sx), startY_(sy), startDx_(sdx), startDy_(sdy) {}

void Entity::reset() {
    x_ = px_ = ox_ = startX_;
    y_ = py_ = oy_ = startY_;
    moveStartUs_ = 0;
    periodUs_ = 1.0f; // movimento "ja terminado": desenha parado na celula
    dx_ = startDx_;
    dy_ = startDy_;
    publish();
}

void Entity::apply(const Move& m, std::int64_t nowUs, float periodMs) {
    beginStep();
    if (m.setDir) {
        dx_ = m.newDx;
        dy_ = m.newDy;
    }
    if (m.dir >= 0) {
        ox_ = x_;
        oy_ = y_;
        moveDir(m.dir, maze_->width());
        moveStartUs_ = nowUs;
        periodUs_ = periodMs * 1000.0f;
    }
    publish();
}

bool Entity::stepInMaze(int d, bool door, bool avoidGhosts) {
    const int w = maze_->width();
    return maze_->moveEntity(id_, x_, y_, (x_ + kDX[d] + w) % w, y_ + kDY[d], door, avoidGhosts);
}

void Entity::moveDir(int d, int mazeWidth) {
    dx_ = kDX[d];
    dy_ = kDY[d];
    x_ = (x_ + dx_ + mazeWidth) % mazeWidth;
    y_ += dy_;
}

void Entity::publish() {
    if (view_) view_->write(makeDrawInfo());
}

DrawInfo Entity::makeDrawInfo() const {
    DrawInfo info;
    info.x = x_;
    info.y = y_;
    info.prevX = ox_;
    info.prevY = oy_;
    info.moveStartUs = moveStartUs_;
    info.periodUs = periodUs_;
    info.dx = dx_;
    info.dy = dy_;
    describe(info);
    return info;
}

} // namespace pac
