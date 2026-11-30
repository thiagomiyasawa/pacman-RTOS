#pragma once
// Classe base de tudo que se move no labirinto (jogador e fantasmas).
// Uma entidade so cuida de logica e de DESCREVER seu estado visual (IDrawable);
// quem desenha e o GraphicsManager.
#include "game/Direction.hpp"
#include "game/Maze.hpp"
#include "graphics/Scene.hpp"

namespace pac {

class Entity;

// O que uma entidade pode consultar/alterar durante o update.
struct World {
    Maze& maze;
    const Entity& player;
    const Entity* chaser; // fantasma "perseguidor" (usado pela estrategia de flanco); pode ser nullptr
    bool scatter;         // fase de dispersao (fantasmas vao para seus cantos)
    long tick;
};

class Entity : public IDrawable {
public:
    virtual void reset();                  // volta ao estado/posicao inicial
    virtual void update(World& world) = 0; // avanca um passo logico
    void hold() { beginStep(); }           // fica parado neste passo (mantem a interpolacao correta)

    // IDrawable: preenche posicao/direcao; a subclasse completa o tipo de sprite
    DrawInfo drawInfo() const final;

    int x() const { return x_; }
    int y() const { return y_; }
    int prevX() const { return px_; }
    int prevY() const { return py_; }
    int dx() const { return dx_; }
    int dy() const { return dy_; }

protected:
    Entity(int startX, int startY, int startDx, int startDy);

    virtual void describe(DrawInfo& info) const = 0; // define kind/id

    void beginStep() { px_ = x_; py_ = y_; }
    void moveDir(int dirIndex, int mazeWidth); // anda uma celula (com wrap no tunel)

    int x_, y_;     // celula atual
    int px_, py_;   // celula anterior
    int dx_, dy_;   // direcao atual

private:
    int startX_, startY_, startDx_, startDy_;
};

} // namespace pac
