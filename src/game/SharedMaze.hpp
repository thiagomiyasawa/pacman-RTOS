#pragma once
// Labirinto em jogo como RECURSO COMPARTILHADO: todas as entidades (cada uma na sua thread) e o Game
// leem e alteram o mesmo mapa. Todo acesso passa por um mutex; cada metodo e atomico.
// Para desenhar, use snapshot(): copia consistente do mapa naquele instante.
#include <memory>
#include <mutex>
#include <utility>

#include "game/Maze.hpp"
#include "graphics/Scene.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

class SharedMaze final : public IMapProvider {
    template <class F>
    auto read(F&& f) const { // executa f(maze) com o mutex travado
        std::lock_guard<IMutex> lk(*mutex_);
        return std::forward<F>(f)(maze_);
    }
    mutable std::unique_ptr<IMutex> mutex_;
    Maze maze_;

public:
    explicit SharedMaze(IThreadAdapter& threads) : mutex_(threads.createMutex()) {}

    // ---- escrita ----
    void load(const Maze& m) { // instala um mapa novo (inicio de fase)
        std::lock_guard<IMutex> lk(*mutex_);
        maze_ = m;
    }
    char consume(int x, int y) { // come ponto/pastilha (x faz wrap); devolve '.' / 'o' ou 0
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.consume(x, y);
    }

    void clearEntities() {
        std::lock_guard<IMutex> lk(*mutex_);
        maze_.clearEntities();
    }
    void place(int id, int x, int y) {
        std::lock_guard<IMutex> lk(*mutex_);
        maze_.place(id, x, y);
    }
    // Movimento de um personagem = alterar o mapa (atomico: checa o destino e troca a ocupacao).
    bool moveEntity(int id, int fx, int fy, int tx, int ty, bool door, bool avoidGhosts = false) {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.moveEntity(id, fx, fy, tx, ty, door, avoidGhosts);
    }
    void setGhostSolid(int id, bool solid) { // false = fantasma comido: passa dentro dos outros
        std::lock_guard<IMutex> lk(*mutex_);
        maze_.setGhostSolid(id, solid);
    }
    bool ghostAt(int x, int y, int exceptId) const { // outro fantasma nessa celula?
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.ghostAt(x, y, exceptId);
    }

    // ---- leitura ----
    bool passable(int x, int y, bool door) const {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.passable(x, y, door);
    }
    int bfsDir(int sx, int sy, int tx, int ty) const {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.bfsDir(sx, sy, tx, ty);
    }
    int width() const { return read([](const Maze& m) { return m.width(); }); }
    int height() const { return read([](const Maze& m) { return m.height(); }); }
    float collectedPercent() const { return read([](const Maze& m) { return m.collectedPercent(); }); }
    int dotsLeft() const { return read([](const Maze& m) { return m.dotsLeft(); }); }
    Maze::Cell playerStart() const { return read([](const Maze& m) { return m.playerStart(); }); }
    Maze::Cell ghostSpawn(int i) const { return read([i](const Maze& m) { return m.ghostSpawn(i); }); }
    Maze::Cell ghostExit() const { return read([](const Maze& m) { return m.ghostExit(); }); }
    Maze::Cell ghostHome() const { return read([](const Maze& m) { return m.ghostHome(); }); }

    // IMapProvider: copia consistente do mapa, pedida pela thread grafica
    std::shared_ptr<const ITileSource> snapshot() const override {
        std::lock_guard<IMutex> lk(*mutex_);
        return std::make_shared<const Maze>(maze_);
    }

};

} // namespace pac
