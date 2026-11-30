#include "game/Ghost.hpp"

#include <cstdlib>

namespace pac {

Ghost::Ghost(int spriteId, int sx, int sy, int release, bool outside)
    : Entity(sx, sy, outside ? -1 : 0, 0),
      spriteId_(spriteId), initialRelease_(release), release_(release), startsOutside_(outside),
      mode_(outside ? GhostMode::Normal : GhostMode::House) {}

void Ghost::reset() {
    Entity::reset();
    release_ = initialRelease_;
    mode_ = startsOutside_ ? GhostMode::Normal : GhostMode::House;
    fright_ = false;
}

void Ghost::describe(DrawInfo& info) const {
    info.id = spriteId_;
    if (mode_ == GhostMode::Eaten) info.kind = SpriteKind::GhostEyes;
    else if (fright_) info.kind = SpriteKind::GhostScared;
    else info.kind = SpriteKind::Ghost;
}

void Ghost::frighten() {
    if (mode_ != GhostMode::Normal && mode_ != GhostMode::Leave) return;
    fright_ = true;
    reverse();
}

void Ghost::eat() {
    mode_ = GhostMode::Eaten;
    fright_ = false;
}

void Ghost::reverse() {
    if (mode_ == GhostMode::Normal) { dx_ = -dx_; dy_ = -dy_; }
}

void Ghost::update(World& w) {
    beginStep();

    switch (mode_) {
        case GhostMode::House:
            if (--release_ <= 0) mode_ = GhostMode::Leave;
            return;
        case GhostMode::Leave: {
            const int d = w.maze.bfsDir(x_, y_, w.maze.ghostExit().x, w.maze.ghostExit().y);
            if (d < 0) { mode_ = GhostMode::Normal; dx_ = -1; dy_ = 0; return; }
            moveDir(d, w.maze.width());
            return;
        }
        case GhostMode::Eaten: {
            const int d = w.maze.bfsDir(x_, y_, w.maze.ghostHome().x, w.maze.ghostHome().y);
            if (d < 0) { mode_ = GhostMode::Leave; fright_ = false; return; }
            moveDir(d, w.maze.width());
            return;
        }
        case GhostMode::Normal:
            if (fright_ && (w.tick % 2 != 0)) return; // assustados andam na metade da velocidade
            moveNormal(w);
            return;
    }
}

// Em cada cruzamento escolhe a direcao (sem inverter) mais perto do alvo.
void Ghost::moveNormal(const World& w) {
    int options[4], n = 0;
    for (int d = 0; d < 4; ++d) {
        if (kDX[d] == -dx_ && kDY[d] == -dy_ && (dx_ != 0 || dy_ != 0)) continue;
        if (w.maze.passable(x_ + kDX[d], y_ + kDY[d], false)) options[n++] = d;
    }
    if (n == 0) { // beco: unica saida e voltar
        for (int d = 0; d < 4; ++d)
            if (kDX[d] == -dx_ && kDY[d] == -dy_ && w.maze.passable(x_ + kDX[d], y_ + kDY[d], false)) moveDir(d, w.maze.width());
        return;
    }

    int best = options[0];
    if (fright_) {
        best = options[std::rand() % n];
    } else {
        int tx, ty;
        if (w.scatter) scatterTarget(w, tx, ty);
        else chaseTarget(w, tx, ty);
        int bestDist = 1 << 30;
        for (int i = 0; i < n; ++i) {
            const int d = options[i];
            const int nx = x_ + kDX[d], ny = y_ + kDY[d];
            const int dist = (nx - tx) * (nx - tx) + (ny - ty) * (ny - ty);
            if (dist < bestDist) { bestDist = dist; best = d; }
        }
    }
    moveDir(best, w.maze.width());
}

// ---------------- estrategias ----------------

void ChaserGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    tx = w.player.x();
    ty = w.player.y();
}
void ChaserGhost::scatterTarget(const World& w, int& tx, int& ty) const { tx = w.maze.width() - 3; ty = -2; }

void AmbushGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    tx = w.player.x() + 4 * w.player.dx();
    ty = w.player.y() + 4 * w.player.dy();
}
void AmbushGhost::scatterTarget(const World&, int& tx, int& ty) const { tx = 2; ty = -2; }

void FlankGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    const int ax = w.player.x() + 2 * w.player.dx();
    const int ay = w.player.y() + 2 * w.player.dy();
    if (w.chaser) {
        tx = 2 * ax - w.chaser->x();
        ty = 2 * ay - w.chaser->y();
    } else {
        tx = ax;
        ty = ay;
    }
}
void FlankGhost::scatterTarget(const World& w, int& tx, int& ty) const { tx = w.maze.width() - 1; ty = w.maze.height(); }

void ShyGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    const int ddx = x_ - w.player.x(), ddy = y_ - w.player.y();
    if (ddx * ddx + ddy * ddy > 64) {
        tx = w.player.x();
        ty = w.player.y();
    } else {
        scatterTarget(w, tx, ty);
    }
}
void ShyGhost::scatterTarget(const World& w, int& tx, int& ty) const { tx = 0; ty = w.maze.height(); }

} // namespace pac
