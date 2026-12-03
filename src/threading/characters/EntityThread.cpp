#include "threading/characters/EntityThread.hpp"

#include <algorithm>
#include <cmath>
#include <mutex>

#include "game/Game.hpp"

namespace pac {

EntityThread::EntityThread(Game& game, std::size_t index, const ThreadSpec& spec)
    : game_(game), index_(index), spec_(spec) {}

void EntityThread::start(IThreadAdapter& threads) {
    thread_ = threads.createPeriodicThread(spec_, [this] { return cycle(); });
}

void EntityThread::join() {
    if (thread_) thread_->join();
}

void EntityThread::setStart(int sx, int sy, int sdx, int sdy) {
    startX_ = sx;
    startY_ = sy;
    startDx_ = sdx;
    startDy_ = sdy;
}

/** Restaura posicao, direcao e dados de movimento iniciais e publica o estado. */
void EntityThread::reset() {
    x_ = px_ = ox_ = startX_;
    y_ = py_ = oy_ = startY_;
    moveStartUs_ = 0;
    periodUs_ = 1.0f; // movimento "ja terminado": desenha parado na celula
    dx_ = startDx_;
    dy_ = startDy_;
    publish();
}

/**
 * Aplica o Move: atualiza a direcao (se m.setDir) e anda uma celula (se m.dir >= 0),
 * registrando origem, instante e duracao do movimento para a interpolacao. Publica ao final.
 */
void EntityThread::apply(const Move& m, std::int64_t nowUs, float periodMs) {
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

void EntityThread::afterMove(const Move&) {}
void EntityThread::afterCollisions() {}

/** Pede ao mapa compartilhado para mover este personagem uma celula (com wrap horizontal). */
bool EntityThread::stepInMaze(int d, bool door, bool avoidGhosts) {
    const int w = maze_->width();
    return maze_->moveEntity(static_cast<int>(index_), x_, y_, (x_ + kDX[d] + w) % w, y_ + kDY[d], door,
                             avoidGhosts);
}

/** Atualiza a direcao para d e avanca uma celula localmente (wrap em x); nao consulta o mapa. */
void EntityThread::moveDir(int d, int mazeWidth) {
    dx_ = kDX[d];
    dy_ = kDY[d];
    x_ = (x_ + dx_ + mazeWidth) % mazeWidth;
    y_ += dy_;
}

/** Escreve o DrawInfo atual no estado compartilhado, se houver view ligada. */
void EntityThread::publish() {
    if (view_) view_->write(makeDrawInfo());
}

/** Preenche o DrawInfo com posicao, origem, tempo do movimento e direcao; describe() define o sprite. */
DrawInfo EntityThread::makeDrawInfo() const {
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

// O ESCALONADOR chama este ciclo a cada periodo do personagem: e o tempo entre execucoes que define a
// velocidade (cada execucao anda 1 celula).
std::uint32_t EntityThread::cycle() {
    constexpr std::uint32_t kIdleMs = 10; // fora do jogo rodando a tarefa fica ociosa
    Game& g = game_;
    if (g.shutdown_.load() || !g.running_.load()) return 0;

    std::lock_guard<IMutex> lk(*g.rules_);
    if (!g.screen_.is(GamePhase::Playing)) return kIdleMs;

    const float periodMs = g.entities_.periodOf(index_, g.level_.difficulty());
    const Move m = plan(*g.shared_.read()); // decide (le o estado publicado e o mapa)
    apply(m, g.threads_.nowUs(), periodMs); // executa: o personagem ja alterou o mapa em plan()
    afterMove(m);                           // regras proprias do personagem (pontuacao...)
    g.checkCollisions();

    if (g.screen_.is(GamePhase::Playing)) {
        afterCollisions();
        if (g.screen_.is(GamePhase::Playing) && g.level_.maze().dotsLeft() <= 0 &&
            g.screen_.goTo(GamePhase::Playing, GamePhase::Won)) {
            g.screen_.setTimer(20);
            g.wakeUi(); // vitoria: a thread de UI gerencia a tela e a troca de fase
        }
    }
    g.commitLocked(); // publica o novo estado (personagens e desenho)
    return static_cast<std::uint32_t>(std::max(1.0f, std::round(periodMs)));
}

} // namespace pac
