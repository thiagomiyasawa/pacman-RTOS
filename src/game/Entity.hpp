#pragma once
// Classe base de tudo que se move no labirinto (jogador e fantasmas).
// Uma entidade cuida da logica e PUBLICA seu estado visual no proprio SharedEntityState (so ela escreve);
// quem desenha e o GraphicsManager, que le esse estado.
#include <cstdint>

#include "game/Direction.hpp"
#include "game/GameState.hpp"
#include "game/Maze.hpp"
#include "game/Move.hpp"
#include "game/SharedEntityState.hpp"
#include "game/SharedMaze.hpp"
#include "graphics/Scene.hpp"

namespace pac {

// O que uma entidade ve ao dar um passo: o estado publicado (somente leitura).
// O mapa NAO vem daqui: as entidades usam o SharedMaze (maze_), que podem ler e alterar com mutex.
using World = GameState;

/**
 * Classe base abstrata de tudo que se move no labirinto (jogador e fantasmas).
 *
 * Guarda posicao, direcao e dados de interpolacao; subclasses implementam plan()
 * (decisao, na thread da entidade) e describe() (tipo de sprite).
 */
class Entity {
public:
    /** Destrutor virtual padrao (permite destruir subclasses via ponteiro para Entity). */
    virtual ~Entity() = default;

    /** Volta a entidade ao estado/posicao inicial e publica o estado visual. */
    virtual void reset();

    /**
     * Thread da entidade: decide o proximo movimento lendo o estado compartilhado
     * (nao altera nada visivel).
     *
     * Parametro world: estado publicado do jogo (somente leitura).
     * Retorno: Move com a decisao; Move{} significa ficar parado.
     */
    virtual Move plan(const World& world) = 0;

    /**
     * Thread do Game: executa o movimento decidido. Move{} = fica parado
     * (mantem a interpolacao correta).
     *
     * Parametro move: movimento retornado por plan().
     * Parametro nowUs: instante (em microssegundos) em que o movimento comecou.
     * Parametro periodMs: quanto tempo (em ms) o movimento leva; o desenho interpola por isso.
     */
    virtual void apply(const Move& move, std::int64_t nowUs, float periodMs);

    /**
     * Liga a entidade ao mapa compartilhado (mutex interno): qualquer entidade pode ler e alterar.
     *
     * Parametro maze: mapa compartilhado (a entidade nao e dona).
     * Parametro id: bit/indice deste personagem na camada de ocupacao.
     */
    void bindMaze(SharedMaze& maze, int id) { maze_ = &maze; id_ = id; }

    /**
     * Liga a entidade ao seu local compartilhado de estado visual (nao e dono; so esta
     * entidade escreve nele). Publica o estado atual na hora.
     *
     * Parametro view: local compartilhado onde o estado visual sera escrito.
     */
    void bindView(SharedEntityState& view) { view_ = &view; publish(); }

    /**
     * Velocidade: multiplicador do periodo (1 = normal, 0.5 = o dobro do tempo entre execucoes).
     *
     * Retorno: fator de velocidade; o padrao e 1.0.
     */
    virtual float speedFactor() const { return 1.0f; }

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
     * Construtor protegido (so subclasses): guarda a posicao e direcao iniciais usadas por reset().
     *
     * Parametro startX: coluna inicial.
     * Parametro startY: linha inicial.
     * Parametro startDx: componente x da direcao inicial.
     * Parametro startDy: componente y da direcao inicial.
     */
    Entity(int startX, int startY, int startDx, int startDy);

    /**
     * Define o tipo de sprite (kind/id) no DrawInfo; implementado pelas subclasses.
     *
     * Parametro info: estrutura de desenho a completar.
     */
    virtual void describe(DrawInfo& info) const = 0;


    /**
     * Escreve o estado visual (posicao, direcao, movimento, sprite) no local compartilhado.
     * Chamar sempre que algo que se ve mudar; as subclasses chamam depois de alterar o proprio estado.
     * Nao faz nada se nenhuma view foi ligada.
     */
    void publish();

    /** Guarda a celula atual como celula anterior (px_, py_); chamado no inicio de cada passo. */
    void beginStep() { px_ = x_; py_ = y_; }

    /**
     * Anda uma celula na direcao dada (com wrap horizontal no tunel), atualizando x_, y_, dx_ e dy_.
     * Nao consulta o mapa.
     *
     * Parametro dirIndex: indice da direcao (indexa kDX/kDY).
     * Parametro mazeWidth: largura do mapa, usada no wrap.
     */
    void moveDir(int dirIndex, int mazeWidth);

    /**
     * Anda uma celula ALTERANDO o mapa compartilhado (thread da entidade, dentro de plan()).
     *
     * Parametro dirIndex: indice da direcao do passo.
     * Parametro door: pode atravessar a porta da casa.
     * Parametro avoidGhosts: false (jogador) ou true (fantasma: nao entra em celula ocupada por outro fantasma).
     * Retorno: true se o passo foi dado; false = bloqueado (o mapa nao muda).
     */
    bool stepInMaze(int dirIndex, bool door, bool avoidGhosts = false);

    SharedMaze* maze_{nullptr}; // mapa compartilhado (nao e dono)
    SharedEntityState* view_{nullptr}; // estado visual compartilhado (nao e dono)
    std::int64_t moveStartUs_{0}; // instante em que o ultimo movimento comecou (desenho)
    float periodUs_{1.0f};        // duracao desse movimento = tempo entre execucoes (desenho)
    int id_{0};                // bit/indice deste personagem na camada de ocupacao
    int x_, y_;     // celula atual
    int px_, py_;   // celula anterior (colisoes)
    int ox_, oy_;   // de onde o ultimo movimento partiu (desenho)
    int dx_, dy_;   // direcao atual

private:
    /**
     * Monta o DrawInfo com posicao/direcao/movimento; describe() completa o tipo de sprite.
     *
     * Retorno: copia do estado visual atual.
     */
    DrawInfo makeDrawInfo() const;
    int startX_, startY_, startDx_, startDy_;
};

} // namespace pac
