#pragma once
// ADAPTER: implementa o port IGraphicsAdapter usando SDL2.
#include "ports/IGraphicsAdapter.hpp"

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;

namespace pac {

/**
 * Adapter grafico concreto: implementa IGraphicsAdapter com SDL2 (janela + renderer 2D).
 * O objeto e dono da janela, do renderer e das texturas criadas.
 */
class SDL2GraphicsAdapter final : public IGraphicsAdapter {
public:
    /** Construtor padrao: nao abre janela; chame initialize() antes de desenhar. */
    SDL2GraphicsAdapter() = default;
    /** Destrutor: chama shutdown() para liberar todos os recursos SDL. */
    ~SDL2GraphicsAdapter() override;

    /**
     * Inicializa o SDL (video), cria a janela centralizada e o renderer (acelerado com vsync, com
     * fallback para software).
     * Parametro title: titulo da janela.
     * Parametro width: largura em pixels.
     * Parametro height: altura em pixels.
     * Retorno: true em caso de sucesso; false se alguma etapa do SDL falhar (erro vai para stderr).
     */
    bool initialize(const std::string& title, int width, int height) override;
    /** Destroi texturas, renderer e janela e encerra o subsistema de video. Idempotente. */
    void shutdown() override;

    /** Bombeia a fila de eventos do SDL (SDL_PumpEvents). Deve rodar na thread dona da janela. */
    void pumpEvents() override;
    /**
     * Limpa o quadro com a cor dada.
     * Parametro color: cor de fundo.
     */
    void clear(Color color) override;
    /** Apresenta na janela o quadro desenhado. */
    void present() override;

    /**
     * Desenha um retangulo preenchido.
     * Parametro x, y: canto superior esquerdo. Parametro w, h: largura e altura.
     * Parametro color: cor de preenchimento.
     */
    void fillRect(float x, float y, float w, float h, Color color) override;
    /**
     * Desenha um circulo preenchido (aproximado por linhas horizontais de 1 pixel).
     * Parametro cx, cy: centro. Parametro radius: raio.
     * Parametro color: cor de preenchimento.
     */
    void fillCircle(float cx, float cy, float radius, Color color) override;
    /**
     * Desenha um triangulo preenchido via SDL_RenderGeometry.
     * Parametro a, b, c: vertices. Parametro color: cor de preenchimento.
     */
    void fillTriangle(Point a, Point b, Point c, Color color) override;

    /**
     * Cria uma textura SDL (filtro nearest, blend alpha) a partir de pixels RGBA8.
     * Parametro w, h: dimensoes. Parametro rgba: w*h*4 bytes (copiados).
     * Retorno: id da textura, ou -1 se o renderer nao existe, rgba e nulo ou a criacao falhou.
     */
    TextureId createTexture(int w, int h, const std::uint8_t* rgba) override;
    /**
     * Desenha uma textura escalada para w x h, rotacionada em torno do centro.
     * Parametro id: textura (ids invalidos sao ignorados). Parametro x, y: canto superior esquerdo.
     * Parametro w, h: tamanho de destino. Parametro angleDeg: rotacao em graus.
     */
    void drawTexture(TextureId id, float x, float y, float w, float h, double angleDeg) override;

    /** Retorno: milissegundos desde a inicializacao do SDL (SDL_GetTicks). */
    std::uint32_t ticksMs() const override;
    /**
     * Espera bloqueando a thread (SDL_Delay).
     * Parametro ms: duracao em milissegundos.
     */
    void delayMs(std::uint32_t ms) override;

private:
    /**
     * Define a cor de desenho atual do renderer.
     * Parametro c: cor a usar nas proximas primitivas.
     */
    void setColor(Color c);

    SDL_Window* window_{nullptr};
    SDL_Renderer* renderer_{nullptr};
    std::vector<SDL_Texture*> textures_;
};

} // namespace pac
