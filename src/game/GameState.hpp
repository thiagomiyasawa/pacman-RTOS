#pragma once
// Estado atual do jogo como RECURSO COMPARTILHADO.
//   - Leem:     as entidades (jogador/fantasmas) e o proprio Game; a thread grafica le os quadros da StateQueue.
//   - Escreve:  somente o Game. SharedGameState::write() e privado e so o Game e friend.
// O estado publicado e imutavel (shared_ptr<const GameState>): quem le recebe uma copia consistente
// e nunca ve o Game no meio de uma atualizacao.
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include "game/Maze.hpp"
#include "ports/IThreadAdapter.hpp"
#include "graphics/Scene.hpp"

namespace pac {

/**
 * Posicao (x, y) em celulas e direcao (dx, dy) de uma entidade.
 */
struct Pos {
    int x{0}, y{0};
    int dx{0}, dy{0};
};

/**
 * Instantanea completa do estado do jogo (menu, partida, HUD, pausa), publicada de forma imutavel.
 */
struct GameState {
    // menu principal
    bool menu{false};
    MenuInfo menuInfo;
    long menuTick{0};

    // partida
    long tick{0};
    bool scatter{true};           // fase de dispersao (fantasmas vao para seus cantos)
    Pos player;
    Pos chaser;                   // fantasma "perseguidor" (usado pela estrategia de flanco)
    // Dados coletados pela thread do jogo ao postar o quadro na fila (o shared_ das entidades nao os preenche):
    // a thread grafica so consome e desenha, sem consultar mais nada do jogo.
    std::shared_ptr<const ITileSource> map;  // copia consistente do labirinto naquele instante
    std::vector<DrawInfo> entities;          // estado visual de cada entidade (0 = jogador, 1..4 = fantasmas)
    FrameInfo frame;
    HudInfo hud;
    bool flash{false};
    bool pellets{true};
    bool paused{false};
    MenuInfo pauseInfo;
};

class Game;

/**
 * Ultimo estado publicado do jogo; leitura por qualquer thread, escrita so pelo Game.
 */
class SharedGameState {
public:
    /** Construtor. Parametro threads: adapter usado para criar o mutex interno. */
    explicit SharedGameState(IThreadAdapter& threads) : mutex_(threads.createMutex()) {}

    using Ptr = std::shared_ptr<const GameState>;

    /**
     * Le o estado atual (qualquer thread, protegido por mutex).
     *
     * Retorno: ponteiro para estado imutavel (copia consistente).
     */
    Ptr read() const {
        std::lock_guard<IMutex> lk(*mutex_);
        return state_;
    }

private:
    friend class Game; // unico escritor
    /** Substitui o estado publicado (so o Game). Parametro s: novo estado. */
    void write(Ptr s) {
        std::lock_guard<IMutex> lk(*mutex_);
        state_ = std::move(s);
    }

    mutable std::unique_ptr<IMutex> mutex_;
    Ptr state_{std::make_shared<const GameState>()};
};

// Fila de quadros: o Game POSTA um estado completo sempre que algo muda; a thread grafica CONSOME.
// Limitada: se a thread grafica atrasar, o estado mais antigo e descartado.
class StateQueue {
public:
    /** Construtor. Parametro threads: adapter usado para criar o mutex interno. */
    explicit StateQueue(IThreadAdapter& threads) : mutex_(threads.createMutex()) {}

    using Item = std::shared_ptr<const GameState>;

    /**
     * Retira todos os estados pendentes.
     *
     * Retorno: estados do mais antigo ao mais novo (a fila fica vazia).
     */
    std::vector<Item> popAll() {
        std::lock_guard<IMutex> lk(*mutex_);
        std::vector<Item> out(items_.begin(), items_.end());
        items_.clear();
        return out;
    }

private:
    friend class Game; // unico escritor
    /** Enfileira um estado (so o Game); descarta o mais antigo se a fila estiver cheia. Parametro s: estado a postar. */
    void push(Item s) {
        std::lock_guard<IMutex> lk(*mutex_);
        if (items_.size() >= kCapacity) items_.pop_front();
        items_.push_back(std::move(s));
    }

    static constexpr std::size_t kCapacity = 8;
    std::unique_ptr<IMutex> mutex_;
    std::deque<Item> items_;
};

} // namespace pac
