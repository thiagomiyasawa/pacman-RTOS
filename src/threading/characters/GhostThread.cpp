#include "threading/characters/GhostThread.hpp"

namespace pac {

GhostThread::GhostThread(Game& game, std::size_t index, const char* name, int spriteId, IRandomAdapter& random)
    : EntityThread(game, index, ThreadSpec{name, prio::Ghost}), spriteId_(spriteId), rng_(random.create()) {}

/** Posicao inicial da fase: direcao esquerda se nasce fora da casa; senao parado. */
void GhostThread::configure(int x, int y, float releasePct, bool startsOutside) {
    setStart(x, y, startsOutside ? -1 : 0, 0);
    releasePct_ = releasePct;
    startsOutside_ = startsOutside;
}

/** Restaura modo inicial, tira o medo, zera o bloqueio e volta a ser solido no mapa. */
void GhostThread::reset() {
    EntityThread::reset();
    mode_ = startsOutside_ ? GhostMode::Normal : GhostMode::House;
    fright_ = false;
    blocked_ = 0;
    if (maze_) maze_->setGhostSolid(static_cast<int>(index()), true);
    publish(); // EntityThread::reset() publicou antes de modo/medo voltarem ao inicio
}

/** Escolhe o sprite: olhos (Eaten), assustado ou fantasma normal. */
void GhostThread::describe(DrawInfo& info) const {
    info.id = spriteId_;
    if (mode_ == GhostMode::Eaten) info.kind = SpriteKind::GhostEyes;
    else if (fright_) info.kind = SpriteKind::GhostScared;
    else info.kind = SpriteKind::Ghost;
}

/** Assusta o fantasma (ignorado em House/Eaten) e inverte a direcao. */
void GhostThread::frighten() {
    if (mode_ != GhostMode::Normal && mode_ != GhostMode::Leave) return;
    fright_ = true;
    reverse(); // publica
}

/** Vira olhos (Eaten), tira o medo e deixa de ser solido para outros fantasmas. */
void GhostThread::eat() {
    mode_ = GhostMode::Eaten;
    fright_ = false;
    if (maze_) maze_->setGhostSolid(static_cast<int>(index()), false); // olhos: passam dentro dos outros
    publish();
}

/** Inverte dx/dy (so em Normal) e publica. */
void GhostThread::reverse() {
    if (mode_ == GhostMode::Normal) { dx_ = -dx_; dy_ = -dy_; }
    publish();
}

/**
 * House: pede liberacao ao atingir releasePct. Leave: segue BFS ate a saida da casa.
 * Eaten: segue BFS ate a casa. Normal: usa chooseNormalDir(). Depois tenta andar no mapa
 * compartilhado; se barrado, conta o bloqueio e fica parado.
 */
Move GhostThread::plan(const World& w) {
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
void GhostThread::apply(const Move& m, std::int64_t nowUs, float periodMs) {
    EntityThread::apply(m, nowUs, periodMs);
    switch (m.event) {
        case Release:     mode_ = GhostMode::Leave; break;
        case EnterNormal: mode_ = GhostMode::Normal; break;
        case EnterLeave:  // chegou em casa: volta a ser solido
            mode_ = GhostMode::Leave;
            fright_ = false;
            maze_->setGhostSolid(static_cast<int>(index()), true);
            break;
        default: break;
    }
    publish(); // o modo pode ter mudado depois de EntityThread::apply()
}

/**
 * Em cada cruzamento escolhe a direcao (sem inverter) mais perto do alvo.
 * Assustado: escolhe ao acaso entre as opcoes. Retorna o indice da direcao, ou -1 para esperar.
 */
int GhostThread::chooseNormalDir(const World& w) {
    const int id = static_cast<int>(index());
    // celula livre: passavel e sem outro fantasma
    auto open = [&](int d) {
        return maze_->passable(x_ + kDX[d], y_ + kDY[d], false) && !maze_->ghostAt(x_ + kDX[d], y_ + kDY[d], id);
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

} // namespace pac
