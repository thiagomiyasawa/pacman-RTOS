#pragma once
// PORT: contrato que qualquer biblioteca grafica precisa cumprir.
// Nada aqui depende de SDL (ou de qualquer outra lib externa).
#include <cstdint>
#include <string>
#include <vector>

namespace pac {

struct Color {
    std::uint8_t r{0}, g{0}, b{0}, a{255};
};

struct Point {
    float x{0}, y{0};
};

using TextureId = int;

class IGraphicsAdapter {
public:
    virtual ~IGraphicsAdapter() = default;

    // ciclo de vida
    virtual bool initialize(const std::string& title, int width, int height) = 0;
    virtual void shutdown() = 0;

    // processa eventos da janela; deve rodar na MESMA thread que criou a janela
    virtual void pumpEvents() {}

    // quadro
    virtual void clear(Color color) = 0;
    virtual void present() = 0;

    // primitivas 2D
    virtual void fillRect(float x, float y, float w, float h, Color color) = 0;
    virtual void fillCircle(float cx, float cy, float radius, Color color) = 0;
    virtual void fillTriangle(Point a, Point b, Point c, Color color) = 0;

    // texturas/sprites a partir de pixels RGBA8 ja decodificados (w*h*4 bytes).
    // Devolve -1 em caso de falha.
    virtual TextureId createTexture(int w, int h, const std::uint8_t* rgba) = 0;
    virtual void drawTexture(TextureId id, float x, float y, float w, float h, double angleDeg = 0.0) = 0;

    // tempo
    virtual std::uint32_t ticksMs() const = 0;
    virtual void delayMs(std::uint32_t ms) = 0;
};

} // namespace pac
