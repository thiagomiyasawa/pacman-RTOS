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

/**
 * Envoltorio thread-safe de um Maze: cada metodo trava o mutex e delega ao Maze correspondente
 * (mesma semantica de parametros e retorno dos metodos de Maze, salvo indicado).
 */
class SharedMaze final : public IMapProvider {
    /**
     * Executa f(maze) com o mutex travado.
     *
     * Parametro f: funcao/lambda que recebe const Maze&.
     * Retorno: o que f devolver.
     */
    template <class F>
    auto read(F&& f) const {
        std::lock_guard<IMutex> lk(*mutex_);
        return std::forward<F>(f)(maze_);
    }
    mutable std::unique_ptr<IMutex> mutex_;
    Maze maze_;

public:
    /** Construtor. Parametro threads: adapter usado para criar o mutex. */
    explicit SharedMaze(IThreadAdapter& threads) : mutex_(threads.createMutex()) {}

    // ---- escrita ----
    /** Instala um mapa novo (inicio de fase). Parametro m: mapa a copiar. */
    void load(const Maze& m) {
        std::lock_guard<IMutex> lk(*mutex_);
        maze_ = m;
    }
    /** Come ponto/pastilha (x faz wrap). Parametro x, y: celula. Retorno: '.' / 'o' ou 0. */
    char consume(int x, int y) {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.consume(x, y);
    }

    /** Remove todos os personagens do mapa. */
    void clearEntities() {
        std::lock_guard<IMutex> lk(*mutex_);
        maze_.clearEntities();
    }
    /** Coloca o personagem id na celula (x, y). */
    void place(int id, int x, int y) {
        std::lock_guard<IMutex> lk(*mutex_);
        maze_.place(id, x, y);
    }
    // Movimento de um personagem = alterar o mapa (atomico: checa o destino e troca a ocupacao).
    // Parametro id: personagem. Parametro fx, fy: origem. Parametro tx, ty: destino.
    // Parametro door: pode atravessar a porta. Parametro avoidGhosts: recusa celula com outro fantasma.
    // Retorno: true se moveu.
    bool moveEntity(int id, int fx, int fy, int tx, int ty, bool door, bool avoidGhosts = false) {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.moveEntity(id, fx, fy, tx, ty, door, avoidGhosts);
    }
    /** Define se o fantasma id e solido (false = comido: passa dentro dos outros). */
    void setGhostSolid(int id, bool solid) {
        std::lock_guard<IMutex> lk(*mutex_);
        maze_.setGhostSolid(id, solid);
    }
    /** Retorno: true se ha outro fantasma solido (diferente de exceptId) na celula (x, y). */
    bool ghostAt(int x, int y, int exceptId) const {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.ghostAt(x, y, exceptId);
    }

    // ---- leitura ----
    /** Retorno: se a celula (x, y) e passavel (door = pode usar a porta). */
    bool passable(int x, int y, bool door) const {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.passable(x, y, door);
    }
    /** Retorno: direcao do primeiro passo do caminho minimo de (sx, sy) a (tx, ty); -1 se chegou/sem caminho. */
    int bfsDir(int sx, int sy, int tx, int ty) const {
        std::lock_guard<IMutex> lk(*mutex_);
        return maze_.bfsDir(sx, sy, tx, ty);
    }
    /** Retorno: largura do mapa em celulas. */
    int width() const { return read([](const Maze& m) { return m.width(); }); }
    /** Retorno: altura do mapa em celulas. */
    int height() const { return read([](const Maze& m) { return m.height(); }); }
    /** Retorno: porcentagem (0..100) de pontos ja comidos na fase. */
    float collectedPercent() const { return read([](const Maze& m) { return m.collectedPercent(); }); }
    /** Retorno: pontos/pastilhas restantes. */
    int dotsLeft() const { return read([](const Maze& m) { return m.dotsLeft(); }); }
    /** Retorno: celula inicial do jogador. */
    Maze::Cell playerStart() const { return read([](const Maze& m) { return m.playerStart(); }); }
    /** Parametro i: 0 = saida; 1..3 = casa. Retorno: celula de nascimento do fantasma i. */
    Maze::Cell ghostSpawn(int i) const { return read([i](const Maze& m) { return m.ghostSpawn(i); }); }
    /** Retorno: celula de saida da casa dos fantasmas. */
    Maze::Cell ghostExit() const { return read([](const Maze& m) { return m.ghostExit(); }); }
    /** Retorno: celula de retorno dos fantasmas comidos. */
    Maze::Cell ghostHome() const { return read([](const Maze& m) { return m.ghostHome(); }); }

    // IMapProvider: copia consistente do mapa, pedida pela thread grafica.
    // Retorno: copia imutavel do Maze naquele instante.
    std::shared_ptr<const ITileSource> snapshot() const override {
        std::lock_guard<IMutex> lk(*mutex_);
        return std::make_shared<const Maze>(maze_);
    }

};

} // namespace pac
