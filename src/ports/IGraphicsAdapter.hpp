#pragma once
// PORT: contrato que qualquer biblioteca grafica precisa cumprir.
// Nada aqui depende de SDL (ou de qualquer outra lib externa).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace pac {

/** Cor RGBA com 8 bits por canal (a = opacidade; 255 = opaco). */
struct Color {
    std::uint8_t r{0}, g{0}, b{0}, a{255};
};

/** Ponto 2D em coordenadas de tela (pixels, origem no canto superior esquerdo). */
struct Point {
    float x{0}, y{0};
};

/** Identificador opaco de uma textura criada por createTexture (-1 = invalido). */
using TextureId = int;

/**
 * Interface de saida grafica 2D. Implementacoes concretas (ex.: SDL2GraphicsAdapter)
 * desenham em uma janela; o jogo so conhece esta interface.
 */
class IGraphicsAdapter {
public:
    virtual ~IGraphicsAdapter() = default;

    /**
     * Cria a janela e o contexto de desenho.
     *
     * Parametro title: titulo da janela.
     * Parametro width: largura da area de desenho em pixels.
     * Parametro height: altura da area de desenho em pixels.
     * Retorno: true se a inicializacao teve sucesso, false caso contrario.
     */
    virtual bool initialize(const std::string& title, int width, int height) = 0;

    /** Libera texturas, contexto e janela. Pode ser chamada mais de uma vez. */
    virtual void shutdown() = 0;

    /**
     * Processa os eventos da janela. Deve rodar na MESMA thread que criou a janela.
     * Implementacao padrao: nao faz nada.
     */
    virtual void pumpEvents() {}

    /**
     * Preenche todo o quadro com uma cor.
     *
     * Parametro color: cor de fundo.
     */
    virtual void clear(Color color) = 0;

    /** Exibe na tela o quadro desenhado desde o ultimo clear(). */
    virtual void present() = 0;

    /**
     * Desenha um retangulo preenchido.
     *
     * Parametro x: coordenada X do canto superior esquerdo.
     * Parametro y: coordenada Y do canto superior esquerdo.
     * Parametro w: largura.
     * Parametro h: altura.
     * Parametro color: cor de preenchimento.
     */
    virtual void fillRect(float x, float y, float w, float h, Color color) = 0;

    /**
     * Desenha um circulo preenchido.
     *
     * Parametro cx: X do centro.
     * Parametro cy: Y do centro.
     * Parametro radius: raio em pixels.
     * Parametro color: cor de preenchimento.
     */
    virtual void fillCircle(float cx, float cy, float radius, Color color) = 0;

    /**
     * Desenha um triangulo preenchido.
     *
     * Parametro a: primeiro vertice.
     * Parametro b: segundo vertice.
     * Parametro c: terceiro vertice.
     * Parametro color: cor de preenchimento.
     */
    virtual void fillTriangle(Point a, Point b, Point c, Color color) = 0;

    /**
     * Cria uma textura (sprite) a partir de pixels RGBA8 ja decodificados.
     *
     * Parametro w: largura da imagem em pixels.
     * Parametro h: altura da imagem em pixels.
     * Parametro rgba: pixels RGBA8 (w*h*4 bytes); o adapter copia os dados.
     * Retorno: identificador da textura, ou -1 em caso de falha.
     */
    virtual TextureId createTexture(int w, int h, const std::uint8_t* rgba) = 0;

    /**
     * Cria uma textura a partir de um sprite-base cujo corpo e vermelho, trocando o vermelho pela cor body.
     * Olhos e pupilas (brancos/azuis) ficam intactos; o vermelho da a intensidade (sombreamento).
     *
     * Implementacao padrao: materializa uma copia recolorida (bom para PC). Um adapter de hardware com
     * pouca RAM deve SOBRESCREVER: guardar so (rgba, body) e aplicar recolorRed() durante o blit, sem
     * alocar a textura. Por isso rgba deve permanecer valido (dados const na flash).
     *
     * Parametro w, h: dimensoes. Parametro rgba: pixels RGBA8 do sprite-base (w*h*4 bytes).
     * Parametro body: cor RGB do corpo. Retorno: identificador da textura, ou -1 em caso de falha.
     */
    virtual TextureId createRecoloredTexture(int w, int h, const std::uint8_t* rgba, const std::uint8_t body[3]) {
        if (!rgba) return -1;
        std::vector<std::uint8_t> px(rgba, rgba + static_cast<std::size_t>(w) * h * 4);
        for (std::size_t i = 0; i + 3 < px.size(); i += 4) recolorRed(&px[i], body);
        return createTexture(w, h, px.data());
    }

    /**
     * Troca, in place, o pixel RGBA por uma versao com o vermelho substituido por body (se for vermelho).
     * Util tanto na copia do PC quanto no blit de um adapter embarcado (por pixel, sem alocar).
     */
    static void recolorRed(std::uint8_t* px, const std::uint8_t body[3]) {
        const int r = px[0], g = px[1], b = px[2];
        if (r > g + 40 && r > b + 40)
            for (int c = 0; c < 3; ++c) px[c] = static_cast<std::uint8_t>(body[c] * r / 255);
    }

    /**
     * Desenha uma textura, escalada para w x h, com rotacao opcional.
     *
     * Parametro id: textura devolvida por createTexture (id invalido e ignorado).
     * Parametro x: X do canto superior esquerdo do destino.
     * Parametro y: Y do canto superior esquerdo do destino.
     * Parametro w: largura de destino.
     * Parametro h: altura de destino.
     * Parametro angleDeg: rotacao em graus, em torno do centro (padrao 0).
     */
    virtual void drawTexture(TextureId id, float x, float y, float w, float h, double angleDeg = 0.0) = 0;

    /** Retorno: milissegundos decorridos desde a inicializacao da biblioteca grafica. */
    virtual std::uint32_t ticksMs() const = 0;

    /**
     * Bloqueia a thread atual por um tempo.
     *
     * Parametro ms: duracao da espera em milissegundos.
     */
    virtual void delayMs(std::uint32_t ms) = 0;
};

} // namespace pac
