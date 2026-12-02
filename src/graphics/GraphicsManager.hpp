#pragma once
// Gerenciador grafico: unico responsavel por desenhar a cena.
// Coleta o estado das entidades (IDrawable), do labirinto (ITileSource) e do HUD,
// decide sprites/animacoes e desenha via PORT (IGraphicsAdapter).
// Nunca depende de uma biblioteca concreta.
#include <memory>
#include <string>
#include <vector>

#include "graphics/Scene.hpp"
#include "graphics/SpriteSheet.hpp"
#include "ports/IGraphicsAdapter.hpp"

namespace pac {

class StateQueue;
struct GameState;

/**
 * Gerenciador grafico: monta e desenha cada quadro (labirinto, entidades, HUD, menus)
 * usando apenas o port IGraphicsAdapter.
 */
class GraphicsManager {
public:
    /**
     * Construtor.
     * Parametro port: adapter grafico concreto; o gerenciador assume a posse dele.
     */
    explicit GraphicsManager(std::unique_ptr<IGraphicsAdapter> port);

    /**
     * Inicializa o adapter grafico e cria a janela.
     * Parametro title: titulo da janela.
     * Parametro width: largura da janela em pixels.
     * Parametro height: altura da janela em pixels.
     * Retorno: true se a inicializacao funcionou.
     */
    bool init(const std::string& title, int width, int height);
    // Fila de quadros do jogo: render() consome o que o Game postou e desenha o mais novo,
    // interpolando o movimento pelo tempo decorrido desde o ultimo passo logico.
    /**
     * Liga a fila de quadros que render() consome.
     * Parametro frames: fila do jogo (nao e dona; deve viver mais que o gerenciador).
     */
    void attachFrames(StateQueue* frames) { frames_ = frames; }
    // Mapa: o proprio gerenciador coleta o estado do labirinto a cada quadro (nao vem no quadro do Game).
    /**
     * Liga a fonte do estado do mapa.
     * Parametro map: provedor de snapshots do labirinto (nao e dono).
     */
    void attachMap(const IMapProvider* map) { map_ = map; }
    // Entidades: o gerenciador le o estado visual de cada uma direto do local compartilhado dela
    // (so a entidade escreve); nao vem no quadro do Game.
    /**
     * Registra as entidades desenhaveis (jogador e fantasmas).
     * Parametro entities: lista de ponteiros nao-donos; a lista e movida para dentro do gerenciador.
     */
    void attachEntities(std::vector<const IDrawable*> entities) { entities_ = std::move(entities); }
    /**
     * Desenha um quadro completo: consome a fila, interpola o movimento e desenha menu ou partida.
     * Nao faz nada se nao houver fila ou ainda nao existir nenhum quadro recebido.
     */
    void render();

    /**
     * Cria as texturas dos sprites embutidos no executavel.
     * Retorno: true se todos os sprites foram criados.
     */
    bool loadSprites();

    /**
     * Encerra o adapter grafico e libera a janela.
     */
    void shutdown();

    // --- cena ---
    /**
     * Processa os eventos da janela/sistema.
     */
    void pumpEvents(); // so na thread grafica (dona da janela)
    /**
     * Inicia um quadro limpando a tela.
     * Parametro background: cor de fundo.
     */
    void beginFrame(Color background);
    /**
     * Desenha as paredes, portas, pontos e pastilhas do labirinto.
     * Parametro maze: fonte dos tiles.
     * Parametro frame: dados do quadro (tamanho da celula e origem).
     * Parametro flash: true pinta as bordas das paredes de branco (efeito de fase vencida).
     * Parametro showPellets: false esconde as pastilhas grandes (piscar).
     */
    void drawMaze(const ITileSource& maze, const FrameInfo& frame, bool flash, bool showPellets);
    /**
     * Desenha jogador e fantasmas escolhendo sprite, direcao e animacao conforme a fase.
     * Parametro entities: entidades a desenhar (ponteiros nulos sao ignorados).
     * Parametro frame: dados do quadro, usados na interpolacao do movimento.
     */
    void drawEntities(const std::vector<const IDrawable*>& entities, const FrameInfo& frame);
    /**
     * Desenha pontuacao, recorde, nivel, vidas e a mensagem central.
     * Parametro hud: dados do HUD.
     */
    void drawHud(const HudInfo& hud);
    /**
     * Desenha o menu principal (ou a tela de controles) com o desfile animado.
     * Parametro menu: itens, selecao e tamanho da janela.
     * Parametro tick: contador usado para animar o desfile.
     */
    void drawMenu(const MenuInfo& menu, long tick);
    /**
     * Desenha o menu de pausa como overlay sobre a partida.
     * Parametro menu: itens, selecao e tamanho da janela.
     */
    void drawPauseMenu(const MenuInfo& menu);
    /**
     * Finaliza o quadro e apresenta o resultado na tela.
     */
    void endFrame();

    // --- primitivas ---
    /**
     * Preenche um retangulo.
     * Parametro x, y: canto superior esquerdo. Parametro w, h: largura e altura. Parametro c: cor.
     */
    void rect(float x, float y, float w, float h, Color c);
    /**
     * Preenche um circulo.
     * Parametro cx, cy: centro. Parametro r: raio. Parametro c: cor.
     */
    void circle(float cx, float cy, float r, Color c);
    /**
     * Preenche um triangulo.
     * Parametro a, b, c: vertices. Parametro color: cor.
     */
    void triangle(Point a, Point b, Point c, Color color);
    /**
     * Desenha texto com a fonte bitmap 5x7 embutida (minusculas viram maiusculas; caracteres sem glifo ficam em branco).
     * Parametro x, y: canto superior esquerdo. Parametro s: texto. Parametro scale: tamanho do pixel da fonte. Parametro c: cor.
     */
    void text(float x, float y, const std::string& s, int scale, Color c);
    /**
     * Desenha texto centralizado horizontalmente em cx.
     * Parametros: como em text(), com cx no lugar de x.
     */
    void textCentered(float cx, float y, const std::string& s, int scale, Color c);
    /**
     * Calcula a largura em pixels de um texto.
     * Parametro s: texto. Parametro scale: tamanho do pixel da fonte.
     * Retorno: largura em pixels (0 se o texto for vazio).
     */
    static float textWidth(const std::string& s, int scale);

    // --- tempo (delegado ao adapter) ---
    /**
     * Retorno: milissegundos decorridos segundo o adapter.
     */
    std::uint32_t ticksMs() const;
    /**
     * Espera pelo tempo dado.
     * Parametro ms: duracao em milissegundos.
     */
    void delayMs(std::uint32_t ms);

private:
    /**
     * Desenha um sprite quadrado centralizado.
     * Parametro id: textura. Parametro cx, cy: centro em pixels. Parametro size: lado em pixels. Parametro angleDeg: rotacao em graus.
     */
    void drawSprite(TextureId id, float cx, float cy, float size, double angleDeg = 0.0);

    std::unique_ptr<IGraphicsAdapter> port_;
    Sprites sprites_{};
    StateQueue* frames_{nullptr};
    const IMapProvider* map_{nullptr};
    std::vector<const IDrawable*> entities_; // fontes de estado visual (uma por entidade)
    std::shared_ptr<const GameState> current_; // ultimo quadro consumido
};

} // namespace pac
