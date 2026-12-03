#include "game/EntityManager.hpp"

namespace pac {

EntityManager::EntityManager(Game& game, IThreadAdapter& threads, IRandomAdapter& random,
                             const DesiredDirection* direction, SharedMaze& maze) {
    for (std::size_t i = 0; i < kCount; ++i) views_.push_back(std::make_unique<SharedEntityState>(threads));

    // um personagem por classe (entidade + thread), na ordem dos indices
    auto player = std::make_unique<PlayerThread>(game, direction);
    player_ = player.get();
    threads_.push_back(std::move(player));
    ghosts_.push_back(addGhost<ChaserThread>(game, random));
    ghosts_.push_back(addGhost<AmbushThread>(game, random));
    ghosts_.push_back(addGhost<FlankThread>(game, random));
    ghosts_.push_back(addGhost<ShyThread>(game, random));

    for (std::size_t i = 0; i < threads_.size(); ++i) {
        threads_[i]->bindMaze(maze);      // todos compartilham o mesmo mapa
        threads_[i]->bindView(*views_[i]); // cada um escreve so no proprio estado visual
    }
}

void EntityManager::start(IThreadAdapter& threads) {
    for (auto& t : threads_) t->start(threads);
}

void EntityManager::join() {
    for (auto& t : threads_) t->join(); // as tarefas usam membros das derivadas: juntar antes de destruir
    threads_.clear();
}

// Configura jogador e fantasmas com as posicoes do mapa atual (os personagens sao os mesmos a cada fase).
void EntityManager::configure(const Level& level) {
    const SharedMaze& maze = level.maze();
    const Maze::Cell start = maze.playerStart();
    player_->configure(start.x, start.y);

    // fantasmas: o primeiro nasce na saida 'X' (ja perseguindo); os outros na casa ('1', '2', '3')
    const Maze::Cell s0 = maze.ghostSpawn(0), s1 = maze.ghostSpawn(1);
    const Maze::Cell s2 = maze.ghostSpawn(2), s3 = maze.ghostSpawn(3);
    // cada fantasma sai da casa quando o jogador ja comeu essa % dos pontos da fase; quanto maior a fase,
    // menor a porcentagem (releaseScale diminui), entao saem mais cedo
    ghosts_[0]->configure(s0.x, s0.y, 0.0f, true); // nasce fora da casa
    ghosts_[1]->configure(s1.x, s1.y, level.releasePct(10.0f), false);
    ghosts_[2]->configure(s2.x, s2.y, level.releasePct(30.0f), false);
    ghosts_[3]->configure(s3.x, s3.y, level.releasePct(50.0f), false);
}

// Reposiciona todas as entidades no mapa.
void EntityManager::reset(SharedMaze& maze) {
    maze.clearEntities();
    for (std::size_t i = 0; i < threads_.size(); ++i) {
        threads_[i]->reset();
        maze.place(static_cast<int>(i), threads_[i]->x(), threads_[i]->y()); // posicao inicial no mapa
    }
}

// Periodo base (jogador ou fantasma) dividido pelo fator de velocidade da entidade.
float EntityManager::periodOf(std::size_t i, const Difficulty& diff) const {
    const float base = (i == 0) ? diff.playerPeriodMs() : diff.ghostPeriodMs();
    return base / threads_[i]->speedFactor();
}

void EntityManager::frighten() {
    for (auto& g : ghosts_) g->frighten();
}

void EntityManager::clearFright() {
    for (auto& g : ghosts_) g->clearFright();
}

void EntityManager::reverseGhosts() {
    for (auto& g : ghosts_) g->reverse();
}

// Colisao = mesma celula ou troca de posicao no mesmo passo.
bool EntityManager::checkCollisions(int& eaten) {
    const EntityThread& p = *player_;
    for (auto& g : ghosts_) {
        if (!g->collidable()) continue;
        const bool same = g->x() == p.x() && g->y() == p.y();
        const bool swapped = g->x() == p.prevX() && g->y() == p.prevY() &&
                             g->prevX() == p.x() && g->prevY() == p.y();
        if (!same && !swapped) continue;

        if (!g->frightened()) return true; // o jogador morre
        g->eat();
        ++eaten;
    }
    return false;
}

std::vector<DrawInfo> EntityManager::drawInfos() const {
    std::vector<DrawInfo> out;
    for (const auto& v : views_) out.push_back(v->drawInfo());
    return out;
}

} // namespace pac
