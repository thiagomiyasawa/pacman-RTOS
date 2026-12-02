#pragma once
#include "game/Entity.hpp"
#include "ports/IRandomAdapter.hpp"

namespace pac {

/** Modos do fantasma: na casa, saindo da casa, em jogo normal, ou comido (so olhos voltando para casa). */
enum class GhostMode { House, Leave, Normal, Eaten };

/**
 * Fantasma generico: movimento e estados (casa, saida, normal, comido, assustado).
 * Cada subclasse define apenas SUA estrategia de alvo.
 */
class Ghost : public Entity {
public:
    /** Volta ao estado inicial (modo, medo, bloqueio e solidez no mapa) e publica. */
    void reset() override;

    /**
     * Decide o movimento conforme o modo atual (esperar liberacao, sair, voltar para casa ou
     * perseguir/dispersar) e tenta andar no mapa compartilhado.
     *
     * Parametro world: estado publicado do jogo (jogador, perseguidor, modo dispersao).
     * Retorno: Move com direcao e/ou evento de mudanca de modo; dir = -1 se ficou parado.
     */
    Move plan(const World& world) override;

    /**
     * Executa o movimento (via Entity::apply) e aplica o evento de mudanca de modo, se houver.
     *
     * Parametro move: movimento retornado por plan().
     * Parametro nowUs: instante em que o movimento comecou.
     * Parametro periodMs: duracao do movimento em ms.
     */
    void apply(const Move& move, std::int64_t nowUs, float periodMs) override;

    /**
     * Assustado: metade da velocidade (o dobro do tempo entre execucoes).
     *
     * Retorno: 0.5 se assustado e em modo Normal; caso contrario 1.0.
     */
    float speedFactor() const override { return (fright_ && mode_ == GhostMode::Normal) ? 0.5f : 1.0f; }

    /** Pastilha de poder: assusta o fantasma (so em Normal/Leave) e inverte a direcao. */
    void frighten();
    /** Encerra o estado assustado e republica o estado visual. */
    void clearFright() { fright_ = false; publish(); }
    /** Foi comido pelo jogador: vira olhos (Eaten), deixa de estar assustado e de ser solido no mapa. */
    void eat();
    /** Inverte a direcao (troca dispersao/perseguicao); so tem efeito em modo Normal. */
    void reverse();

    /** Retorno: modo atual do fantasma. */
    GhostMode mode() const { return mode_; }
    /** Retorno: true se o fantasma esta assustado. */
    bool frightened() const { return fright_; }
    /** Retorno: true se pode colidir com o jogador (modo Normal ou Leave). */
    bool collidable() const { return mode_ == GhostMode::Normal || mode_ == GhostMode::Leave; }

protected:
    /**
     * Construtor protegido (so subclasses).
     *
     * Parametro spriteId: indice do sprite/cor do fantasma.
     * Parametro startX: coluna inicial.
     * Parametro startY: linha inicial.
     * Parametro releasePct: porcentagem de pontos comidos que libera o fantasma da casa.
     * Parametro startsOutside: true se comeca fora da casa (modo Normal), false se comeca dentro (House).
     * Parametro random: fabrica de geradores; o fantasma cria o SEU gerador (movimento quando assustado).
     */
    Ghost(int spriteId, int startX, int startY, float releasePct, bool startsOutside, IRandomAdapter& random);

    /**
     * Define o sprite: olhos se comido, assustado se com medo, senao fantasma normal (com o spriteId).
     *
     * Parametro info: estrutura de desenho a completar.
     */
    void describe(DrawInfo& info) const override;

    // estrategia (em coordenadas de celula; pode apontar para fora do mapa)

    /**
     * Estrategia de perseguicao: calcula a celula alvo no modo perseguicao.
     *
     * Parametro world: estado publicado do jogo.
     * Parametro tx: (saida) coluna alvo.
     * Parametro ty: (saida) linha alvo.
     */
    virtual void chaseTarget(const World& world, int& tx, int& ty) const = 0;
    /**
     * Estrategia de dispersao: calcula a celula alvo (canto do mapa) no modo dispersao.
     *
     * Parametro w: estado publicado do jogo.
     * Parametro tx: (saida) coluna alvo.
     * Parametro ty: (saida) linha alvo.
     */
    virtual void scatterTarget(const World& w, int& tx, int& ty) const = 0;

private:
    /**
     * Em modo Normal, escolhe a direcao (sem inverter) que leva mais perto do alvo
     * (ou aleatoria se assustado).
     *
     * Parametro world: estado publicado do jogo.
     * Retorno: indice da direcao escolhida; -1 = fica parado.
     */
    int chooseNormalDir(const World& world);
    /** Eventos de mudanca de modo enviados de plan() para apply() via Move::event. */
    enum Event { None = 0, Release, EnterNormal, EnterLeave };

    int spriteId_;
    float releasePct_; // porcentagem de pontos comidos que libera o fantasma da casa
    bool startsOutside_;
    GhostMode mode_;
    bool fright_{false};
    static constexpr int kMaxBlocked = 3;
    int blocked_{0}; // ciclos seguidos barrado por outro fantasma (anti-impasse na casa/porta)
    std::unique_ptr<IRandom> rng_; // gerador proprio deste fantasma (so a tarefa dele o usa)
};

// --- quatro estrategias ---

/** Persegue diretamente o jogador. */
class ChaserGhost final : public Ghost {
public:
    /**
     * Construtor (sprite 0).
     *
     * Parametro x: coluna inicial.
     * Parametro y: linha inicial.
     * Parametro releasePct: porcentagem de pontos comidos que libera da casa.
     * Parametro outside: true se comeca fora da casa.
     * Parametro random: fabrica de geradores aleatorios.
     */
    ChaserGhost(int x, int y, float releasePct, bool outside, IRandomAdapter& random) : Ghost(0, x, y, releasePct, outside, random) {}
protected:
    /** Alvo de perseguicao: a propria celula do jogador. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto superior direito. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

/** Mira 4 celulas a frente do jogador. */
class AmbushGhost final : public Ghost {
public:
    /**
     * Construtor (sprite 1).
     *
     * Parametro x: coluna inicial.
     * Parametro y: linha inicial.
     * Parametro releasePct: porcentagem de pontos comidos que libera da casa.
     * Parametro outside: true se comeca fora da casa.
     * Parametro random: fabrica de geradores aleatorios.
     */
    AmbushGhost(int x, int y, float releasePct, bool outside, IRandomAdapter& random) : Ghost(1, x, y, releasePct, outside, random) {}
protected:
    /** Alvo de perseguicao: 4 celulas a frente do jogador. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto superior esquerdo. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

/** Mira o ponto oposto ao perseguidor em relacao a 2 celulas a frente do jogador. */
class FlankGhost final : public Ghost {
public:
    /**
     * Construtor (sprite 2).
     *
     * Parametro x: coluna inicial.
     * Parametro y: linha inicial.
     * Parametro releasePct: porcentagem de pontos comidos que libera da casa.
     * Parametro outside: true se comeca fora da casa.
     * Parametro random: fabrica de geradores aleatorios.
     */
    FlankGhost(int x, int y, float releasePct, bool outside, IRandomAdapter& random) : Ghost(2, x, y, releasePct, outside, random) {}
protected:
    /** Alvo de perseguicao: reflexo do perseguidor em torno do ponto 2 celulas a frente do jogador. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto inferior direito. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

/** Persegue de longe, mas foge para o canto quando chega perto. */
class ShyGhost final : public Ghost {
public:
    /**
     * Construtor (sprite 3).
     *
     * Parametro x: coluna inicial.
     * Parametro y: linha inicial.
     * Parametro releasePct: porcentagem de pontos comidos que libera da casa.
     * Parametro outside: true se comeca fora da casa.
     * Parametro random: fabrica de geradores aleatorios.
     */
    ShyGhost(int x, int y, float releasePct, bool outside, IRandomAdapter& random) : Ghost(3, x, y, releasePct, outside, random) {}
protected:
    /** Alvo de perseguicao: o jogador se estiver longe (distancia > 8 celulas); senao o canto de dispersao. */
    void chaseTarget(const World& w, int& tx, int& ty) const override;
    /** Alvo de dispersao: canto inferior esquerdo. */
    void scatterTarget(const World& w, int& tx, int& ty) const override;
};

} // namespace pac
