#pragma once
// Jogador (prio::Player): entidade + thread. Vira conforme a direcao pedida na entrada, come o que
// encontra e avanca o relogio do jogo (pontuacao, fim do medo, alternancia dispersao/perseguicao).
#include "game/DesiredDirection.hpp"
#include "threading/Priorities.hpp"
#include "threading/characters/EntityThread.hpp"

namespace pac {

class PlayerThread final : public EntityThread {
public:
    static constexpr std::size_t kIndex = 0;

    /**
     * Parametro game: jogo dono do jogador.
     * Parametro input: de onde le a direcao pedida (nullptr = segue em frente); deve viver mais que a thread.
     */
    PlayerThread(Game& game, const DesiredDirection* input)
        : EntityThread(game, kIndex, ThreadSpec{"Player", prio::Player}), input_(input) {}

    /** Define a posicao inicial da fase (comeca virado para a esquerda). Parametro x: coluna. Parametro y: linha. */
    void configure(int x, int y) { setStart(x, y, -1, 0); }

protected:
    /** Vira se a direcao desejada estiver livre, anda no mapa compartilhado e consome o que houver no destino. */
    Move plan(const World& world) override;
    /** Sprite do jogador. */
    void describe(DrawInfo& info) const override { info.kind = SpriteKind::Player; }
    /** Pontua o que foi comido (ponto/pastilha de poder) e avanca o tick do jogo. */
    void afterMove(const Move& m) override;
    /** Conta o medo e alterna dispersao/perseguicao (pausado enquanto ha fantasmas assustados). */
    void afterCollisions() override;

private:
    const DesiredDirection* input_;
};

} // namespace pac
