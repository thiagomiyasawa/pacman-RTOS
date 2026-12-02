#include "assets/SpriteData.hpp"

#include <cstring>

namespace pac {

// Busca linear na tabela kSprites comparando os nomes.
const SpriteData* findSprite(const char* name) {
    for (int i = 0; i < kSpriteCount; ++i)
        if (std::strcmp(kSprites[i].name, name) == 0) return &kSprites[i];
    return nullptr;
}

} // namespace pac
