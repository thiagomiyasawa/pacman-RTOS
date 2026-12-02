#pragma once
#include "game/DesiredDirection.hpp"
#include "game/Entity.hpp"

namespace pac {

/** Entidade controlada pelo jogador: vira conforme a direcao pedida na entrada e come o que encontra. */
class Player final : public Entity {
public:
    /**
     * Construtor: o jogador comeca virado para a esquerda.
     *
     * Parametro startX: coluna inicial.
     * Parametro startY: linha inicial.
     * Parametro input: de onde o jogador le a direcao pedida (nullptr = segue em frente).
     */
    Player(int startX, int startY, const DesiredDirection* input);

    /**
     * Decide o movimento: vira se a direcao desejada estiver livre, anda no mapa
     * compartilhado e consome o que houver na celula de destino.
     *
     * Parametro world: nao usado.
     * Retorno: Move com direcao, nova direcao e o que foi comido (Move{} se bloqueado).
     */
    Move plan(const World& world) override;

protected:
    /**
     * Define o sprite como jogador.
     *
     * Parametro info: estrutura de desenho a completar (kind = Player).
     */
    void describe(DrawInfo& info) const override { info.kind = SpriteKind::Player; }

private:
    const DesiredDirection* input_;
};

} // namespace pac
