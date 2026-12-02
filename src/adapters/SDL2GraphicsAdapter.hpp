#pragma once
// ADAPTER: implementa o port IGraphicsAdapter usando SDL2.
#include "ports/IGraphicsAdapter.hpp"

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;

namespace pac {

class SDL2GraphicsAdapter final : public IGraphicsAdapter {
public:
    SDL2GraphicsAdapter() = default;
    ~SDL2GraphicsAdapter() override;

    bool initialize(const std::string& title, int width, int height) override;
    void shutdown() override;

    void pumpEvents() override;
    void clear(Color color) override;
    void present() override;

    void fillRect(float x, float y, float w, float h, Color color) override;
    void fillCircle(float cx, float cy, float radius, Color color) override;
    void fillTriangle(Point a, Point b, Point c, Color color) override;

    TextureId createTexture(int w, int h, const std::uint8_t* rgba) override;
    void drawTexture(TextureId id, float x, float y, float w, float h, double angleDeg) override;

    std::uint32_t ticksMs() const override;
    void delayMs(std::uint32_t ms) override;

private:
    void setColor(Color c);

    SDL_Window* window_{nullptr};
    SDL_Renderer* renderer_{nullptr};
    std::vector<SDL_Texture*> textures_;
};

} // namespace pac
