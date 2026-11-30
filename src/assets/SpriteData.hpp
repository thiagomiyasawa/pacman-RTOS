#pragma once
// Sprites ja convertidos para pixels RGBA8 e embutidos no executavel.
// A tabela kSprites e gerada no build por tools/sprite_packer a partir de assets/*.png.
#include <cstdint>

namespace pac {

struct SpriteData {
    const char* name;           // caminho relativo sem extensao, ex.: "player_images/1"
    int w, h;
    const std::uint8_t* rgba;   // w * h * 4 bytes
};

extern const SpriteData kSprites[]; // gerado
extern const int kSpriteCount;      // gerado

const SpriteData* findSprite(const char* name); // nullptr se nao existir

} // namespace pac
