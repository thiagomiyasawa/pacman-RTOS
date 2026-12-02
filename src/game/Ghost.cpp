#include "game/Ghost.hpp"

namespace pac {

/** Comeca em Normal (direcao esquerda) se fora da casa; senao em House, parado. */
Ghost::Ghost(int spriteId, int sx, int sy, float releasePct, bool outside, IRandomAdapter& random)
    : Entity(sx, sy, outside ? -1 : 0, 0),
      spriteId_(spriteId), releasePct_(releasePct), startsOutside_(outside),
      mode_(outside ? GhostMode::Normal : GhostMode::House), rng_(random.create()) {}

/** Restaura modo inicial, tira o medo, zera o bloqueio e volta a ser solido no mapa. */
void Ghost::reset() {
    Entity::reset();
    mode_ = startsOutside_ ? GhostMode::Normal : GhostMode::House;
    fright_ = false;
    blocked_ = 0;
    if (maze_) maze_->setGhostSolid(id_, true);
    publish(); // Entity::reset() publicou antes de modo/medo voltarem ao inicio
}

/** Escolhe o sprite: olhos (Eaten), assustado ou fantasma normal. */
void Ghost::describe(DrawInfo& info) const {
    info.id = spriteId_;
    if (mode_ == GhostMode::Eaten) info.kind = SpriteKind::GhostEyes;
    else if (fright_) info.kind = SpriteKind::GhostScared;
    else info.kind = SpriteKind::Ghost;
}

/** Assusta o fantasma (ignorado em House/Eaten) e inverte a direcao. */
void Ghost::frighten() {
    if (mode_ != GhostMode::Normal && mode_ != GhostMode::Leave) return;
    fright_ = true;
    reverse(); // publica
}

/** Vira olhos (Eaten), tira o medo e deixa de ser solido para outros fantasmas. */
void Ghost::eat() {
    mode_ = GhostMode::Eaten;
    fright_ = false;
    if (maze_) maze_->setGhostSolid(id_, false); // olhos: passam dentro dos outros fantasmas
    publish();
}

/** Inverte dx/dy (so em Normal) e publica. */
void Ghost::reverse() {
    if (mode_ == GhostMode::Normal) { dx_ = -dx_; dy_ = -dy_; }
    publish();
}

/**
 * House: pede liberacao ao atingir releasePct. Leave: segue BFS ate a saida da casa.
 * Eaten: segue BFS ate a casa. Normal: usa chooseNormalDir(). Depois tenta andar no mapa
 * compartilhado; se barrado, conta o bloqueio e fica parado.
 */
Move Ghost::plan(const World& w) {
    Move m;
    switch (mode_) {
        case GhostMode::House:
            if (maze_->collectedPercent() >= releasePct_) m.event = Release; // sai quando comeram pontos suficientes
            break;
        case GhostMode::Leave: {
            const Maze::Cell ex = maze_->ghostExit();
            const int d = maze_->bfsDir(x_, y_, ex.x, ex.y);
            if (d < 0) {
                m.event = EnterNormal;
                m.setDir = true;
                m.newDx = -1;
                m.newDy = 0;
            } else {
                m.dir = d;
            }
            break;
        }
        case GhostMode::Eaten: {
            const Maze::Cell home = maze_->ghostHome();
            const int d = maze_->bfsDir(x_, y_, home.x, home.y);
            if (d < 0) m.event = EnterLeave;
            else m.dir = d;
            break;
        }
        case GhostMode::Normal:
            m.dir = chooseNormalDir(w);
            break;
    }
    // o fantasma anda alterando o mapa compartilhado (a porta so abre ao sair/voltar para a casa).
    // Nao entra na celula de outro fantasma: espera. Se ficar barrado varios ciclos (dois frente a frente na
    // porta da casa, p.ex.), atravessa o outro para nao travar para sempre.
    if (m.dir >= 0) {
        const bool door = mode_ == GhostMode::Leave || mode_ == GhostMode::Eaten;
        // olhos (Eaten) atravessam os outros fantasmas
        if (stepInMaze(m.dir, door, mode_ != GhostMode::Eaten && blocked_ < kMaxBlocked)) {
            blocked_ = 0;
        } else {
            ++blocked_;
            m.dir = -1;
        }
    }
    return m;
}

/** Aplica o movimento e executa a transicao de modo pedida pelo evento do Move. */
void Ghost::apply(const Move& m, std::int64_t nowUs, float periodMs) {
    Entity::apply(m, nowUs, periodMs);
    switch (m.event) {
        case Release:     mode_ = GhostMode::Leave; break;
        case EnterNormal: mode_ = GhostMode::Normal; break;
        case EnterLeave:  // chegou em casa: volta a ser solido
            mode_ = GhostMode::Leave;
            fright_ = false;
            maze_->setGhostSolid(id_, true);
            break;
        default: break;
    }
    publish(); // o modo pode ter mudado depois de Entity::apply()
}

/**
 * Em cada cruzamento escolhe a direcao (sem inverter) mais perto do alvo.
 * Assustado: escolhe ao acaso entre as opcoes. Retorna o indice da direcao, ou -1 para esperar.
 */
int Ghost::chooseNormalDir(const World& w) {
    // lambda open(d): true se a celula vizinha na direcao d e passavel e sem outro fantasma
    // celula livre: passavel e sem outro fantasma
    auto open = [&](int d) {
        return maze_->passable(x_ + kDX[d], y_ + kDY[d], false) && !maze_->ghostAt(x_ + kDX[d], y_ + kDY[d], id_);
    };
    int options[4], n = 0;
    for (int d = 0; d < 4; ++d) {
        if (kDX[d] == -dx_ && kDY[d] == -dy_ && (dx_ != 0 || dy_ != 0)) continue;
        if (open(d)) options[n++] = d;
    }
    if (n == 0) { // beco (ou outros fantasmas na frente): a unica saida e voltar, se estiver livre
        for (int d = 0; d < 4; ++d)
            if (kDX[d] == -dx_ && kDY[d] == -dy_ && open(d)) return d;
        return -1; // sem saida livre: espera
    }

    int best = options[0];
    if (fright_) {
        best = options[rng_->range(0, n - 1)];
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
    return best;
}

// ---------------- estrategias ----------------

/** Alvo: a celula do jogador. */
void ChaserGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    tx = w.player.x;
    ty = w.player.y;
}
/** Alvo: canto superior direito (fora do mapa). */
void ChaserGhost::scatterTarget(const World&, int& tx, int& ty) const { tx = maze_->width() - 3; ty = -2; }

/** Alvo: 4 celulas a frente do jogador. */
void AmbushGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    tx = w.player.x + 4 * w.player.dx;
    ty = w.player.y + 4 * w.player.dy;
}
/** Alvo: canto superior esquerdo (fora do mapa). */
void AmbushGhost::scatterTarget(const World&, int& tx, int& ty) const { tx = 2; ty = -2; }

/** Alvo: reflexo da posicao do perseguidor em torno do ponto 2 celulas a frente do jogador. */
void FlankGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    const int ax = w.player.x + 2 * w.player.dx;
    const int ay = w.player.y + 2 * w.player.dy;
    tx = 2 * ax - w.chaser.x;
    ty = 2 * ay - w.chaser.y;
}
/** Alvo: canto inferior direito (fora do mapa). */
void FlankGhost::scatterTarget(const World&, int& tx, int& ty) const { tx = maze_->width() - 1; ty = maze_->height(); }

/** Alvo: o jogador se a distancia for maior que 8 celulas (64 ao quadrado); senao o canto de dispersao. */
void ShyGhost::chaseTarget(const World& w, int& tx, int& ty) const {
    const int ddx = x_ - w.player.x, ddy = y_ - w.player.y;
    if (ddx * ddx + ddy * ddy > 64) {
        tx = w.player.x;
        ty = w.player.y;
    } else {
        scatterTarget(w, tx, ty);
    }
}
/** Alvo: canto inferior esquerdo (fora do mapa). */
void ShyGhost::scatterTarget(const World&, int& tx, int& ty) const { tx = 0; ty = maze_->height(); }

} // namespace pac
