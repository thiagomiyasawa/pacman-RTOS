#include "game/Level.hpp"

#include <algorithm>

namespace pac {

Level::Level(std::vector<Maze> mazes, IThreadAdapter& threads, IRandomAdapter& random)
    : mazes_(std::move(mazes)), maze_(threads), mutex_(threads.createMutex()), rng_(random.create()) {}

// Aplica a dificuldade da fase e sorteia o mapa (tudo sob o mutex: ninguem ve a fase pela metade).
void Level::start(int number) {
    std::lock_guard<IMutex> lk(*mutex_);
    startLocked(number);
}

// Fase seguinte: ler o numero e avancar numa so trava.
void Level::next() {
    std::lock_guard<IMutex> lk(*mutex_);
    startLocked(number_ + 1);
}

int Level::number() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return number_;
}

Difficulty Level::difficulty() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return diff_;
}

std::uint32_t Level::tickMs() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return static_cast<std::uint32_t>(diff_.tickMs);
}

float Level::releasePct(float basePct) const {
    std::lock_guard<IMutex> lk(*mutex_);
    return basePct * diff_.releaseScale;
}

void Level::startLocked(int number) {
    number_ = number;
    diff_ = Difficulty::forLevel(number_);
    pickMaze();
}

// Sorteia um mapa da biblioteca (diferente do anterior, se houver mais de um) e o instala.
void Level::pickMaze() {
    const int n = static_cast<int>(mazes_.size());
    int idx = rng_->range(0, n - 1);
    if (n > 1 && idx == currentMaze_) // nao repete o mapa anterior
        idx = (idx + 1 + rng_->range(0, n - 2)) % n;
    currentMaze_ = idx;
    maze_.load(mazes_[idx]); // copia limpa: pontos intactos
}

// A janela cabe no maior mapa da biblioteca; os menores ficam centralizados.
int Level::windowWidth() const {
    int w = MIN_WINDOW_W;
    for (const Maze& m : mazes_) w = std::max(w, m.width() * CELL);
    return w;
}

// Altura = maior mapa + HUDs (minimo MIN_WINDOW_H).
int Level::windowHeight() const {
    int h = MIN_WINDOW_H;
    for (const Maze& m : mazes_) h = std::max(h, m.height() * CELL + HUD_TOP + HUD_BOTTOM);
    return h;
}

} // namespace pac
