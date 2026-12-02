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

class GraphicsManager {
public:
    explicit GraphicsManager(std::unique_ptr<IGraphicsAdapter> port);

    bool init(const std::string& title, int width, int height);
    // Fila de quadros do jogo: render() consome o que o Game postou e desenha o mais novo,
    // interpolando o movimento pelo tempo decorrido desde o ultimo passo logico.
    void attachFrames(StateQueue* frames) { frames_ = frames; }
    // Mapa: o proprio gerenciador coleta o estado do labirinto a cada quadro (nao vem no quadro do Game).
    void attachMap(const IMapProvider* map) { map_ = map; }
    // Entidades: o gerenciador le o estado visual de cada uma direto do local compartilhado dela
    // (so a entidade escreve); nao vem no quadro do Game.
    void attachEntities(std::vector<const IDrawable*> entities) { entities_ = std::move(entities); }
    void render();

    bool loadSprites();           // cria as texturas dos sprites embutidos
    void shutdown();

    // --- cena ---
    void pumpEvents(); // so na thread grafica (dona da janela)
    void beginFrame(Color background);
    void drawMaze(const ITileSource& maze, const FrameInfo& frame, bool flash, bool showPellets);
    void drawEntities(const std::vector<const IDrawable*>& entities, const FrameInfo& frame);
    void drawHud(const HudInfo& hud);
    void drawMenu(const MenuInfo& menu, long tick);
    void drawPauseMenu(const MenuInfo& menu); // overlay sobre a partida
    void endFrame();

    // --- primitivas ---
    void rect(float x, float y, float w, float h, Color c);
    void circle(float cx, float cy, float r, Color c);
    void triangle(Point a, Point b, Point c, Color color);
    void text(float x, float y, const std::string& s, int scale, Color c);
    void textCentered(float cx, float y, const std::string& s, int scale, Color c);
    static float textWidth(const std::string& s, int scale);

    // --- tempo (delegado ao adapter) ---
    std::uint32_t ticksMs() const;
    void delayMs(std::uint32_t ms);

private:
    void drawSprite(TextureId id, float cx, float cy, float size, double angleDeg = 0.0);

    std::unique_ptr<IGraphicsAdapter> port_;
    Sprites sprites_{};
    StateQueue* frames_{nullptr};
    const IMapProvider* map_{nullptr};
    std::vector<const IDrawable*> entities_; // fontes de estado visual (uma por entidade)
    std::shared_ptr<const GameState> current_; // ultimo quadro consumido
};

} // namespace pac
