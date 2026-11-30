#pragma once
#include "game/Entity.hpp"

namespace pac {

enum class GhostMode { House, Leave, Normal, Eaten };

// Fantasma generico: movimento e estados (casa, saida, normal, comido, assustado).
// Cada subclasse define apenas SUA estrategia de alvo.
class Ghost : public Entity {
public:
    void reset() override;
    void update(World& world) override;

    void frighten();          // pastilha de poder
    void clearFright() { fright_ = false; }
    void eat();               // foi comido pelo jogador
    void reverse();           // inverte a direcao (troca dispersao/perseguicao)

    GhostMode mode() const { return mode_; }
    bool frightened() const { return fright_; }
    bool collidable() const { return mode_ == GhostMode::Normal || mode_ == GhostMode::Leave; }

protected:
    Ghost(int spriteId, int startX, int startY, int releaseTicks, bool startsOutside);

    void describe(DrawInfo& info) const override;

    // estrategia (em coordenadas de celula; pode apontar para fora do mapa)
    virtual void chaseTarget(const World& world, int& tx, int& ty) const = 0;
    virtual void scatterTarget(const World& w, int& tx, int& ty) const = 0;

private:
    void moveNormal(const World& world);

    int spriteId_;
    int initialRelease_;
    int release_;
    bool startsOutside_;
    GhostMode mode_;
    bool fright_{false};
};

// --- quatro estrategias ---

// Persegue diretamente o jogador.
class ChaserGhost final : public Ghost {
public:
    ChaserGhost(int x, int y, int release, bool outside) : Ghost(0, x, y, release, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

// Mira 4 celulas a frente do jogador.
class AmbushGhost final : public Ghost {
public:
    AmbushGhost(int x, int y, int release, bool outside) : Ghost(1, x, y, release, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

// Mira o ponto oposto ao perseguidor em relacao a 2 celulas a frente do jogador.
class FlankGhost final : public Ghost {
public:
    FlankGhost(int x, int y, int release, bool outside) : Ghost(2, x, y, release, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

// Persegue de longe, mas foge para o canto quando chega perto.
class ShyGhost final : public Ghost {
public:
    ShyGhost(int x, int y, int release, bool outside) : Ghost(3, x, y, release, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
