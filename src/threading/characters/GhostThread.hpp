#pragma once
// Fantasma generico (prio::Ghost; empate = revezam): entidade + thread, com movimento e estados (casa,
// saida, normal, comido, assustado). Cada subclasse define apenas SUA estrategia de alvo.
#include <memory>

#include "ports/IRandomAdapter.hpp"
#include "threading/Priorities.hpp"
#include "threading/characters/EntityThread.hpp"

namespace pac {

/** Modos do fantasma: na casa, saindo da casa, em jogo normal, ou comido (so olhos voltando para casa). */
enum class GhostMode { House, Leave, Normal, Eaten };

class GhostThread : public EntityThread {
public:
    /**
     * Define a posicao e as regras de saida da fase (chamar antes de reset()).
     *
     * Parametro x: coluna inicial. Parametro y: linha inicial.
     * Parametro releasePct: porcentagem de pontos comidos que libera o fantasma da casa.
     * Parametro startsOutside: true se comeca fora da casa (modo Normal), false se dentro (House).
     */
    void configure(int x, int y, float releasePct, bool startsOutside);

    /** Volta ao estado inicial (modo, medo, bloqueio e solidez no mapa) e publica. */
    void reset() override;

    /** Assustado: metade da velocidade (o dobro do tempo entre execucoes), so em modo Normal. */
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
     * Parametro game: jogo dono do fantasma.
     * Parametro index: indice do personagem (1..4).
     * Parametro name: nome da tarefa (literal).
     * Parametro spriteId: indice do sprite/cor do fantasma.
     * Parametro random: fabrica de geradores; o fantasma cria o SEU (movimento quando assustado).
     */
    GhostThread(Game& game, std::size_t index, const char* name, int spriteId, IRandomAdapter& random);

    /**
     * Decide o movimento conforme o modo (esperar liberacao, sair, voltar para casa ou perseguir/dispersar)
     * e tenta andar no mapa compartilhado.
     *
     * Parametro world: estado publicado do jogo (jogador, perseguidor, modo dispersao).
     * Retorno: Move com direcao e/ou evento de mudanca de modo; dir = -1 se ficou parado.
     */
    Move plan(const World& world) override;

    /** Executa o movimento e aplica o evento de mudanca de modo, se houver. */
    void apply(const Move& move, std::int64_t nowUs, float periodMs) override;

    /** Sprite: olhos se comido, assustado se com medo, senao fantasma normal (com o spriteId). */
    void describe(DrawInfo& info) const override;

    // estrategia (em coordenadas de celula; pode apontar para fora do mapa)

    /** Alvo no modo perseguicao. Parametro world: estado publicado. Parametros tx, ty: (saida) celula alvo. */
    virtual void chaseTarget(const World& world, int& tx, int& ty) const = 0;
    /** Alvo (canto do mapa) no modo dispersao. Parametro w: estado publicado. Parametros tx, ty: (saida) celula alvo. */
    virtual void scatterTarget(const World& w, int& tx, int& ty) const = 0;

private:
    /** Em modo Normal escolhe a direcao (sem inverter) mais perto do alvo (aleatoria se assustado); -1 = parado. */
    int chooseNormalDir(const World& world);
    /** Eventos de mudanca de modo enviados de plan() para apply() via Move::event. */
    enum Event { None = 0, Release, EnterNormal, EnterLeave };

    int spriteId_;
    float releasePct_{0.0f}; // porcentagem de pontos comidos que libera o fantasma da casa
    bool startsOutside_{false};
    GhostMode mode_{GhostMode::House};
    bool fright_{false};
    static constexpr int kMaxBlocked = 3;
    int blocked_{0}; // ciclos seguidos barrado por outro fantasma (anti-impasse na casa/porta)
    std::unique_ptr<IRandom> rng_; // gerador proprio deste fantasma (so a tarefa dele o usa)
};

} // namespace pac
