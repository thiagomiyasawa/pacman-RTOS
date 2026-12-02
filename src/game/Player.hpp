#pragma once
#include "game/DesiredDirection.hpp"
#include "game/Entity.hpp"

namespace pac {

class Player final : public Entity {
public:
    // `input`: de onde o jogador le a direcao pedida (nullptr = segue em frente).
    Player(int startX, int startY, const DesiredDirection* input);

    Move plan(const World& world) override;

protected:
    void describe(DrawInfo& info) const override { info.kind = SpriteKind::Player; }

private:
    const DesiredDirection* input_;
};

} // namespace pac
