#define SDL_MAIN_HANDLED
#include "adapters/SDL2GraphicsAdapter.hpp"

#include <SDL.h>

#include <cmath>
#include <cstdio>

namespace pac {

/** Destrutor: libera os recursos via shutdown(). */
SDL2GraphicsAdapter::~SDL2GraphicsAdapter() { shutdown(); }

/** Inicializa SDL, janela e renderer; registra falhas em stderr e retorna false. */
bool SDL2GraphicsAdapter::initialize(const std::string& title, int width, int height) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
        return false;
    }
    window_ = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               width, height, SDL_WINDOW_SHOWN);
    if (!window_) {
        std::fprintf(stderr, "SDL_CreateWindow falhou: %s\n", SDL_GetError());
        return false;
    }
    renderer_ = SDL_CreateRenderer(window_, -1,
                                   SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer_) {
        std::fprintf(stderr, "SDL_CreateRenderer falhou: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    return true;
}

/** Apenas bombeia os eventos do SDL. */
void SDL2GraphicsAdapter::pumpEvents() { SDL_PumpEvents(); }

/** Libera texturas, renderer, janela e o subsistema de video (seguro chamar varias vezes). */
void SDL2GraphicsAdapter::shutdown() {
    for (SDL_Texture* t : textures_)
        if (t) SDL_DestroyTexture(t);
    textures_.clear();
    if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
    if (window_) { SDL_DestroyWindow(window_); window_ = nullptr; }
    if (SDL_WasInit(SDL_INIT_VIDEO)) SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/** Aplica a cor ao renderer. */
void SDL2GraphicsAdapter::setColor(Color c) {
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
}

/** Limpa o quadro com a cor dada. */
void SDL2GraphicsAdapter::clear(Color color) {
    setColor(color);
    SDL_RenderClear(renderer_);
}

/** Apresenta o quadro. */
void SDL2GraphicsAdapter::present() { SDL_RenderPresent(renderer_); }

/** Preenche um retangulo (SDL_RenderFillRectF). */
void SDL2GraphicsAdapter::fillRect(float x, float y, float w, float h, Color color) {
    setColor(color);
    SDL_FRect r{x, y, w, h};
    SDL_RenderFillRectF(renderer_, &r);
}

/**
 * Preenche um circulo desenhando uma faixa horizontal por linha de pixel, com a meia largura
 * calculada por Pitagoras.
 */
void SDL2GraphicsAdapter::fillCircle(float cx, float cy, float radius, Color color) {
    setColor(color);
    const int r = static_cast<int>(std::ceil(radius));
    for (int dy = -r; dy <= r; ++dy) {
        const float d2 = radius * radius - static_cast<float>(dy * dy);
        if (d2 < 0) continue;
        const float half = std::sqrt(d2);
        SDL_FRect row{cx - half, cy + static_cast<float>(dy), half * 2.0f, 1.0f};
        SDL_RenderFillRectF(renderer_, &row);
    }
}

/** Preenche um triangulo com os 3 vertices na mesma cor. */
void SDL2GraphicsAdapter::fillTriangle(Point a, Point b, Point c, Color color) {
    const SDL_Color sc{color.r, color.g, color.b, color.a};
    SDL_Vertex v[3] = {
        {{a.x, a.y}, sc, {0, 0}},
        {{b.x, b.y}, sc, {0, 0}},
        {{c.x, c.y}, sc, {0, 0}},
    };
    SDL_RenderGeometry(renderer_, nullptr, v, 3, nullptr, 0);
}

/** Cria a textura a partir dos pixels RGBA; o id e o indice no vetor textures_. Retorna -1 se falhar. */
TextureId SDL2GraphicsAdapter::createTexture(int w, int h, const std::uint8_t* rgba) {
    if (!renderer_ || !rgba) return -1;
    // a textura copia os pixels, entao o buffer de origem pode ser somente-leitura
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<std::uint8_t*>(rgba), w, h, 32, w * 4,
                                                           SDL_PIXELFORMAT_RGBA32);
    SDL_Texture* tex = surf ? SDL_CreateTextureFromSurface(renderer_, surf) : nullptr;
    if (surf) SDL_FreeSurface(surf);
    if (!tex) return -1;
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest); // pixel art nitido
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    textures_.push_back(tex);
    return static_cast<TextureId>(textures_.size() - 1);
}

/** Desenha a textura com rotacao; ignora ids fora do intervalo. */
void SDL2GraphicsAdapter::drawTexture(TextureId id, float x, float y, float w, float h, double angleDeg) {
    if (id < 0 || id >= static_cast<TextureId>(textures_.size())) return;
    const SDL_FRect dst{x, y, w, h};
    SDL_RenderCopyExF(renderer_, textures_[id], nullptr, &dst, angleDeg, nullptr, SDL_FLIP_NONE);
}

/** Retorna SDL_GetTicks(). */
std::uint32_t SDL2GraphicsAdapter::ticksMs() const { return SDL_GetTicks(); }
void SDL2GraphicsAdapter::delayMs(std::uint32_t ms) { SDL_Delay(ms); }

} // namespace pac
