#pragma once
#include <random>

#include "game/Entity.hpp"

namespace pac {

enum class GhostMode { House, Leave, Normal, Eaten };

// Fantasma generico: movimento e estados (casa, saida, normal, comido, assustado).
// Cada subclasse define apenas SUA estrategia de alvo.
class Ghost : public Entity {
public:
    void reset() override;
    Move plan(const World& world) override;
    void apply(const Move& move, std::int64_t nowUs, float periodMs) override;
    // assustado: metade da velocidade (o dobro do tempo entre execucoes)
    float speedFactor() const override { return (fright_ && mode_ == GhostMode::Normal) ? 0.5f : 1.0f; }

    void frighten();          // pastilha de poder
    void clearFright() { fright_ = false; publish(); }
    void eat();               // foi comido pelo jogador
    void reverse();           // inverte a direcao (troca dispersao/perseguicao)

    GhostMode mode() const { return mode_; }
    bool frightened() const { return fright_; }
    bool collidable() const { return mode_ == GhostMode::Normal || mode_ == GhostMode::Leave; }

protected:
    Ghost(int spriteId, int startX, int startY, float releasePct, bool startsOutside);

    void describe(DrawInfo& info) const override;

    // estrategia (em coordenadas de celula; pode apontar para fora do mapa)
    virtual void chaseTarget(const World& world, int& tx, int& ty) const = 0;
    virtual void scatterTarget(const World& w, int& tx, int& ty) const = 0;

private:
    int chooseNormalDir(const World& world); // -1 = fica parado
    enum Event { None = 0, Release, EnterNormal, EnterLeave };

    int spriteId_;
    float releasePct_; // porcentagem de pontos comidos que libera o fantasma da casa
    bool startsOutside_;
    GhostMode mode_;
    bool fright_{false};
    static constexpr int kMaxBlocked = 3;
    int blocked_{0}; // ciclos seguidos barrado por outro fantasma (anti-impasse na casa/porta)
    std::mt19937 rng_{std::random_device{}()}; // proprio de cada thread (rand() global nao e por thread)
};

// --- quatro estrategias ---

// Persegue diretamente o jogador.
class ChaserGhost final : public Ghost {
public:
    ChaserGhost(int x, int y, float releasePct, bool outside) : Ghost(0, x, y, releasePct, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

// Mira 4 celulas a frente do jogador.
class AmbushGhost final : public Ghost {
public:
    AmbushGhost(int x, int y, float releasePct, bool outside) : Ghost(1, x, y, releasePct, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

// Mira o ponto oposto ao perseguidor em relacao a 2 celulas a frente do jogador.
class FlankGhost final : public Ghost {
public:
    FlankGhost(int x, int y, float releasePct, bool outside) : Ghost(2, x, y, releasePct, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

// Persegue de longe, mas foge para o canto quando chega perto.
class ShyGhost final : public Ghost {
public:
    ShyGhost(int x, int y, float releasePct, bool outside) : Ghost(3, x, y, releasePct, outside) {}
protected:
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
