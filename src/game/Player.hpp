#pragma once
#include "game/Entity.hpp"

namespace pac {

class Player final : public Entity {
public:
    Player(int startX, int startY);

    void reset() override;
    void update(World& world) override;

    void setDesiredDirection(int dx, int dy) { wantDx_ = dx; wantDy_ = dy; }

    // O que foi comido no ultimo passo ('.', 'o' ou 0). Le e zera.
    char takeEaten() { const char c = eaten_; eaten_ = 0; return c; }

protected:
    void describe(DrawInfo& info) const override { info.kind = SpriteKind::Player; }

private:
    int wantDx_{-1}, wantDy_{0};
    char eaten_{0};
};

} // namespace pac
