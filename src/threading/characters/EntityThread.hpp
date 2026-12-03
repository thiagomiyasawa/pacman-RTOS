#pragma once
// Base dos personagens: cada personagem (jogador, 4 fantasmas) e UMA classe que junta a entidade do
// labirinto e a sua thread. Guarda posicao, direcao e dados de interpolacao, PUBLICA o estado visual no
// proprio SharedEntityState (so ela escreve) e roda como tarefa periodica do escalonador: a cada periodo
// decide o movimento (plan), anda no mapa compartilhado (apply), aplica colisoes/vitoria e publica o estado.
// O que e especifico de cada personagem fica nas classes derivadas (plan, describe, ganchos).
#include <cstddef>
#include <cstdint>
#include <memory>

#include "game/Direction.hpp"
#include "game/GameState.hpp"
#include "game/Maze.hpp"
#include "game/Move.hpp"
#include "game/SharedEntityState.hpp"
#include "game/SharedMaze.hpp"
#include "graphics/Scene.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

class Game;

// O que um personagem ve ao decidir: o estado publicado (somente leitura).
// O mapa NAO vem daqui: usam o SharedMaze (maze_), que podem ler e alterar com mutex.
using World = GameState;

/** Personagem = entidade do labirinto + tarefa periodica (indice 0 = jogador, 1..4 = fantasmas). */
class EntityThread {
public:
    /** Destrutor virtual: antes de destruir, chame join() (a tarefa usa os membros das derivadas). */
    virtual ~EntityThread() = default;

    /**
     * Cria a tarefa periodica (ociosa ate o jogo rodar). Chamar so depois do personagem totalmente
     * construido e configurado.
     *
     * Parametro threads: adapter que cria a tarefa.
     */
    void start(IThreadAdapter& threads);

    /** Espera a tarefa terminar (o Game ja sinalizou o encerramento). */
    void join();

    /** Volta o personagem ao estado/posicao inicial e publica o estado visual. */
    virtual void reset();

    /**
     * Liga o personagem ao mapa compartilhado (mutex interno): todos leem e alteram o mesmo mapa.
     *
     * Parametro maze: mapa compartilhado (o personagem nao e dono).
     */
    void bindMaze(SharedMaze& maze) { maze_ = &maze; }

    /**
     * Liga o personagem ao seu local de estado visual (nao e dono; so ele escreve). Publica na hora.
     *
     * Parametro view: local compartilhado onde o estado visual sera escrito.
     */
    void bindView(SharedEntityState& view) { view_ = &view; publish(); }

    /** Retorno: multiplicador do periodo (1 = normal, 0.5 = o dobro do tempo entre execucoes). */
    virtual float speedFactor() const { return 1.0f; }

    /** Retorno: indice do personagem (0 = jogador); tambem o id dele na camada de ocupacao do mapa. */
    std::size_t index() const { return index_; }
    /** Retorno: coluna (x) da celula atual. */
    int x() const { return x_; }
    /** Retorno: linha (y) da celula atual. */
    int y() const { return y_; }
    /** Retorno: coluna (x) da celula anterior (usada em colisoes). */
    int prevX() const { return px_; }
    /** Retorno: linha (y) da celula anterior (usada em colisoes). */
    int prevY() const { return py_; }
    /** Retorno: componente x da direcao atual (-1, 0 ou 1). */
    int dx() const { return dx_; }
    /** Retorno: componente y da direcao atual (-1, 0 ou 1). */
    int dy() const { return dy_; }
    /** Retorno: posicao atual junto com a direcao atual (Pos {x, y, dx, dy}). */
    Pos pos() const { return {x_, y_, dx_, dy_}; }

protected:
    /**
     * Construtor protegido (so derivadas).
     *
     * Parametro game: jogo dono do personagem (deve viver mais que ele).
     * Parametro index: indice do personagem (0 = jogador).
     * Parametro spec: nome e prioridade da tarefa.
     */
    EntityThread(Game& game, std::size_t index, const ThreadSpec& spec);

    /**
     * Define a posicao e direcao iniciais usadas por reset() (muda a cada fase).
     *
     * Parametro sx: coluna inicial. Parametro sy: linha inicial.
     * Parametro sdx: componente x da direcao inicial. Parametro sdy: componente y da direcao inicial.
     */
    void setStart(int sx, int sy, int sdx, int sdy);

    /**
     * Decide o proximo movimento lendo o estado publicado (e o mapa); pode alterar o mapa.
     *
     * Parametro world: estado publicado do jogo (somente leitura).
     * Retorno: Move com a decisao; Move{} = ficar parado.
     */
    virtual Move plan(const World& world) = 0;

    /**
     * Executa o movimento decidido e publica. Move{} = fica parado (mantem a interpolacao correta).
     *
     * Parametro move: movimento retornado por plan().
     * Parametro nowUs: instante (us) em que o movimento comecou.
     * Parametro periodMs: duracao do movimento em ms; o desenho interpola por isso.
     */
    virtual void apply(const Move& move, std::int64_t nowUs, float periodMs);

    /** Define o tipo de sprite (kind/id) no DrawInfo. Parametro info: estrutura de desenho a completar. */
    virtual void describe(DrawInfo& info) const = 0;

    /** Gancho: logo apos o movimento, antes das colisoes (rules_ travado). Parametro m: movimento executado. */
    virtual void afterMove(const Move& m);
    /** Gancho: depois das colisoes, se o jogo ainda esta em Playing (rules_ travado). */
    virtual void afterCollisions();

    /** Escreve o estado visual no local compartilhado; chamar sempre que algo que se ve mudar. */
    void publish();

    /** Guarda a celula atual como anterior (px_, py_); chamado no inicio de cada passo. */
    void beginStep() { px_ = x_; py_ = y_; }

    /** Anda uma celula na direcao dirIndex (wrap horizontal no tunel), sem consultar o mapa. Parametro mazeWidth: largura do mapa. */
    void moveDir(int dirIndex, int mazeWidth);

    /**
     * Anda uma celula ALTERANDO o mapa compartilhado (dentro de plan()).
     *
     * Parametro dirIndex: direcao do passo. Parametro door: pode atravessar a porta da casa.
     * Parametro avoidGhosts: true (fantasma) = nao entra em celula ocupada por outro fantasma.
     * Retorno: true se andou; false = bloqueado (o mapa nao muda).
     */
    bool stepInMaze(int dirIndex, bool door, bool avoidGhosts = false);

    Game& game() { return game_; }

    SharedMaze* maze_{nullptr};        // mapa compartilhado (nao e dono)
    SharedEntityState* view_{nullptr}; // estado visual compartilhado (nao e dono)
    std::int64_t moveStartUs_{0}; // instante em que o ultimo movimento comecou (desenho)
    float periodUs_{1.0f};        // duracao desse movimento = tempo entre execucoes (desenho)
    int x_{0}, y_{0};   // celula atual
    int px_{0}, py_{0}; // celula anterior (colisoes)
    int ox_{0}, oy_{0}; // de onde o ultimo movimento partiu (desenho)
    int dx_{0}, dy_{0}; // direcao atual

private:
    /** Um passo do personagem (corpo da tarefa). Retorno: ms ate o proximo (0 = encerrar). */
    std::uint32_t cycle();
    /** Monta o DrawInfo com posicao/direcao/movimento; describe() completa o tipo de sprite. */
    DrawInfo makeDrawInfo() const;

    Game& game_;
    std::size_t index_;
    ThreadSpec spec_;
    int startX_{0}, startY_{0}, startDx_{0}, startDy_{0};
    std::unique_ptr<IThread> thread_;
};

} // namespace pac
