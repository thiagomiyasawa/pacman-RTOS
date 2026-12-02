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

class Entity {
public:
    virtual ~Entity() = default;

    virtual void reset();                  // volta ao estado/posicao inicial

    // Thread da entidade: decide o proximo movimento lendo o estado compartilhado (nao altera nada visivel).
    virtual Move plan(const World& world) = 0;
    // Thread do Game: executa o movimento decidido. Move{} = fica parado (mantem a interpolacao correta).
    // `nowUs`/`periodMs`: quando o movimento comecou e quanto tempo ele leva (o desenho interpola por isso).
    virtual void apply(const Move& move, std::int64_t nowUs, float periodMs);

    // Liga a entidade ao mapa compartilhado (mutex interno): qualquer entidade pode ler e alterar.
    void bindMaze(SharedMaze& maze, int id) { maze_ = &maze; id_ = id; }

    // Liga a entidade ao seu local compartilhado de estado visual (nao e dono; so esta entidade escreve nele).
    // Publica o estado atual na hora.
    void bindView(SharedEntityState& view) { view_ = &view; publish(); }

    // Velocidade: multiplicador do periodo (1 = normal, 0.5 = o dobro do tempo entre execucoes).
    virtual float speedFactor() const { return 1.0f; }

    int x() const { return x_; }
    int y() const { return y_; }
    int prevX() const { return px_; }
    int prevY() const { return py_; }
    int dx() const { return dx_; }
    int dy() const { return dy_; }
    Pos pos() const { return {x_, y_, dx_, dy_}; }

protected:
    Entity(int startX, int startY, int startDx, int startDy);

    virtual void describe(DrawInfo& info) const = 0; // define kind/id


    // Escreve o estado visual (posicao, direcao, movimento, sprite) no local compartilhado. Chamar sempre que
    // algo que se ve mudar; as subclasses chamam depois de alterar o proprio estado.
    void publish();

    void beginStep() { px_ = x_; py_ = y_; }
    void moveDir(int dirIndex, int mazeWidth); // anda uma celula (com wrap no tunel)

    // Anda uma celula ALTERANDO o mapa compartilhado (thread da entidade, dentro de plan()).
    // `door`: pode atravessar a porta da casa. false = bloqueado (o mapa nao muda).
    // `avoidGhosts`: false (jogador) ou true (fantasma: nao entra em celula ocupada por outro fantasma).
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
    DrawInfo makeDrawInfo() const; // posicao/direcao/movimento; describe() completa o tipo de sprite
    int startX_, startY_, startDx_, startDy_;
};

} // namespace pac
