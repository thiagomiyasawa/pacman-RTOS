#include "graphics/GraphicsManager.hpp"

#include <algorithm>
#include <chrono>

#include "game/GameState.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace pac {

namespace {

/**
 * Glifo da fonte bitmap: caractere e 7 linhas de 5 bits (bit mais alto = coluna esquerda).
 */
struct Glyph {
    char c;
    std::uint8_t rows[7];
};

// Tabela de glifos (A-Z, 0-9, ':', '!', '-', '.').
const Glyph kFont[] = {
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}}, {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}}, {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}}, {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}}, {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}}, {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}}, {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}}, {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {':', {0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00}}, {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}}, {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
};

/**
 * Procura o glifo de um caractere (minusculas viram maiusculas).
 * Parametro c: caractere.
 * Retorno: ponteiro para o glifo, ou nullptr se nao existir.
 */
const Glyph* findGlyph(char c) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    for (const auto& g : kFont)
        if (g.c == c) return &g;
    return nullptr;
}

} // namespace

// Guarda o adapter grafico.
GraphicsManager::GraphicsManager(std::unique_ptr<IGraphicsAdapter> port) : port_(std::move(port)) {}

// Delega ao adapter; false se nao houver adapter.
bool GraphicsManager::init(const std::string& title, int w, int h) {
    return port_ && port_->initialize(title, w, h);
}

// Carrega os sprites no conjunto sprites_ (funcao livre pac::loadSprites).
bool GraphicsManager::loadSprites() { return pac::loadSprites(*port_, sprites_); }

// Encerra o adapter, se existir.
void GraphicsManager::shutdown() {
    if (port_) port_->shutdown();
}

/**
 * Consome todos os quadros pendentes (vale o mais novo) e desenha: menu, ou labirinto + entidades + HUD (+ pausa).
 * O instante atual e gravado em frame.nowUs para a interpolacao.
 */
void GraphicsManager::render() {
    constexpr Color kBlack{0, 0, 0, 255};
    if (!frames_) return;
    for (auto& q : frames_->popAll()) current_ = std::move(q); // consome a fila; vale o mais novo
    if (!current_) return;
    const std::shared_ptr<const GameState> s = current_;

    if (s->menu) {
        beginFrame(kBlack);
        drawMenu(s->menuInfo, s->menuTick);
        endFrame();
        return;
    }

    // interpolacao de cada entidade: tempo decorrido desde o ultimo movimento dela / periodo dela
    FrameInfo frame = s->frame;
    const auto nowUs = std::chrono::duration_cast<std::chrono::microseconds>(
                           std::chrono::steady_clock::now().time_since_epoch()).count();
    frame.nowUs = nowUs;

    beginFrame(kBlack);
    if (map_) { // coleta o estado atual do mapa por conta propria
        if (const auto map = map_->snapshot()) drawMaze(*map, frame, s->flash, s->pellets);
    }
    drawEntities(entities_, frame); // cada entidade e lida do proprio local compartilhado
    drawHud(s->hud);
    if (s->paused) drawPauseMenu(s->pauseInfo);
    endFrame();
}

// Repassa ao adapter.
void GraphicsManager::pumpEvents() { port_->pumpEvents(); }

// Limpa a tela com a cor de fundo.
void GraphicsManager::beginFrame(Color background) { port_->clear(background); }

// Apresenta o quadro desenhado.
void GraphicsManager::endFrame() { port_->present(); }

// Primitivas: apenas repassam ao adapter.
void GraphicsManager::rect(float x, float y, float w, float h, Color c) { port_->fillRect(x, y, w, h, c); }
void GraphicsManager::circle(float cx, float cy, float r, Color c) { port_->fillCircle(cx, cy, r, c); }
void GraphicsManager::triangle(Point a, Point b, Point c, Color col) { port_->fillTriangle(a, b, c, col); }

// Converte centro+tamanho em canto superior esquerdo e desenha a textura.
void GraphicsManager::drawSprite(TextureId id, float cx, float cy, float size, double angleDeg) {
    port_->drawTexture(id, cx - size / 2, cy - size / 2, size, size, angleDeg);
}

// Cada caractere ocupa 6 colunas (5 do glifo + 1 de espaco); a ultima nao conta o espaco.
float GraphicsManager::textWidth(const std::string& s, int scale) {
    if (s.empty()) return 0;
    return static_cast<float>(s.size() * 6 - 1) * static_cast<float>(scale);
}

// Desenha cada pixel aceso do glifo como um retangulo scale x scale.
void GraphicsManager::text(float x, float y, const std::string& s, int scale, Color c) {
    const float sc = static_cast<float>(scale);
    float penX = x;
    for (char ch : s) {
        if (const Glyph* g = findGlyph(ch)) {
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (g->rows[row] & (1 << (4 - col)))
                        port_->fillRect(penX + col * sc, y + row * sc, sc, sc, c);
        }
        penX += 6 * sc;
    }
}

// Centraliza usando textWidth().
void GraphicsManager::textCentered(float cx, float y, const std::string& s, int scale, Color c) {
    text(cx - textWidth(s, scale) / 2.0f, y, s, scale, c);
}

namespace {

constexpr float kSpriteScale = 1.5f; // sprites maiores que a celula, como nos jogos de arcade
constexpr double kRadToDeg = 57.29577951308232;

constexpr Color kBlack{0, 0, 0, 255};
constexpr Color kWallFill{8, 8, 60, 255};
constexpr Color kWallEdge{40, 70, 255, 255};
constexpr Color kWhite{235, 235, 235, 255};
constexpr Color kYellow{255, 220, 0, 255};
constexpr Color kRed{235, 40, 40, 255};
constexpr Color kDoor{255, 150, 200, 255};
constexpr Color kDot{255, 214, 170, 255};

/**
 * Converte um vetor de direcao em indice de sprite.
 * Parametro dx, dy: direcao.
 * Retorno: 0 cima, 1 esquerda, 2 baixo, 3 direita (0 se parado).
 */
int dirIndexOf(int dx, int dy) {
    if (dy < 0) return 0; // cima
    if (dx < 0) return 1; // esquerda
    if (dy > 0) return 2; // baixo
    if (dx > 0) return 3; // direita
    return 0;
}

/**
 * Calcula o centro do sprite em pixels, interpolando entre a celula anterior e a atual.
 * Parametro d: estado visual da entidade. Parametro f: dados do quadro.
 * Parametro cx, cy: saidas com o centro em pixels.
 */
void cellCenter(const DrawInfo& d, const FrameInfo& f, float& cx, float& cy) {
    // progresso do movimento: (passos desde que comecou + fracao do passo atual) / duracao
    const float a = (f.phase == GamePhase::Playing)
                        ? std::clamp(static_cast<float>(f.nowUs - d.moveStartUs) / d.periodUs, 0.0f, 1.0f)
                        : 1.0f;
    const int ddx = d.x - d.prevX, ddy = d.y - d.prevY;
    float fx = static_cast<float>(d.x), fy = static_cast<float>(d.y);
    if (std::abs(ddx) <= 1 && std::abs(ddy) <= 1) { // salto > 1 celula = tunel: nao interpola
        fx = static_cast<float>(d.prevX) + static_cast<float>(ddx) * a;
        fy = static_cast<float>(d.prevY) + static_cast<float>(ddy) * a;
    }
    cx = f.originX + fx * f.cell + f.cell / 2;
    cy = f.originY + fy * f.cell + f.cell / 2;
}

} // namespace

/**
 * Percorre os tiles e desenha cada um. Paredes ganham borda apenas nos lados sem parede vizinha.
 */
void GraphicsManager::drawMaze(const ITileSource& maze, const FrameInfo& f, bool flash, bool showPellets) {
    const Color edge = flash ? kWhite : kWallEdge;
    const int w = maze.tileWidth(), h = maze.tileHeight();
    // Retorna true se (x,y) esta dentro do mapa e e parede; fora do mapa conta como nao-parede.
    auto isWall = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return false;
        return maze.tile(x, y) == '#';
    };
    const float cell = f.cell;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float px = f.originX + static_cast<float>(x) * cell;
            const float py = f.originY + static_cast<float>(y) * cell;
            switch (maze.tile(x, y)) {
                case '#': {
                    port_->fillRect(px, py, cell, cell, kWallFill);
                    const float t = 2;
                    if (!isWall(x, y - 1)) port_->fillRect(px, py, cell, t, edge);
                    if (!isWall(x, y + 1)) port_->fillRect(px, py + cell - t, cell, t, edge);
                    if (!isWall(x - 1, y)) port_->fillRect(px, py, t, cell, edge);
                    if (!isWall(x + 1, y)) port_->fillRect(px + cell - t, py, t, cell, edge);
                    break;
                }
                case '-': port_->fillRect(px, py + cell / 2 - 2, cell, 4, kDoor); break;
                case '.': port_->fillRect(px + cell / 2 - 2, py + cell / 2 - 2, 4, 4, kDot); break;
                case 'o':
                    if (showPellets) port_->fillCircle(px + cell / 2, py + cell / 2, 6, kDot);
                    break;
                default: break;
            }
        }
    }
}

/**
 * Para cada entidade escolhe o sprite: jogador (boca animada, rotacionado pela direcao, ou animacao de morte),
 * fantasma normal, assustado (pisca perto do fim) ou olhos. Some durante a morte e no fim de jogo.
 */
void GraphicsManager::drawEntities(const std::vector<const IDrawable*>& entities, const FrameInfo& f) {
    static const int kMouthCycle[6] = {0, 1, 2, 3, 2, 1}; // fechado -> aberto -> fechado
    const float size = f.cell * kSpriteScale;
    const int anim = static_cast<int>((f.tick / 2) % 2);

    for (const IDrawable* e : entities) {
        if (!e) continue;
        const DrawInfo d = e->drawInfo(); // coleta o estado da entidade
        float cx, cy;
        cellCenter(d, f, cx, cy);
        const int dir = dirIndexOf(d.dx, d.dy);

        if (d.kind == SpriteKind::Player) {
            if (f.phase == GamePhase::GameOver) continue;
            if (f.phase == GamePhase::Dying) {
                const int frame = std::clamp(static_cast<int>(f.deathProgress * 12.0f), 0, 11);
                drawSprite(sprites_.death[frame], cx, cy, size);
                continue;
            }
            int frame = 1;
            if (f.phase == GamePhase::Ready) frame = 0;
            else if (f.phase == GamePhase::Playing) frame = kMouthCycle[f.tick % 6];
            // os sprites olham para a direita; gira conforme a direcao
            const double angle = std::atan2(static_cast<double>(d.dy), static_cast<double>(d.dx)) * kRadToDeg;
            drawSprite(sprites_.player[frame], cx, cy, size, angle);
            continue;
        }

        // fantasmas somem durante a morte do jogador e no fim de jogo
        if (f.phase == GamePhase::Dying || f.phase == GamePhase::GameOver) continue;

        TextureId tex;
        switch (d.kind) {
            case SpriteKind::GhostEyes: tex = sprites_.eyes[dir]; break;
            case SpriteKind::GhostScared: {
                const bool blink = f.frightTimer < 16 && (f.frightTimer / 2) % 2 == 0;
                tex = blink ? sprites_.scared[2] : sprites_.scared[anim];
                break;
            }
            default: tex = sprites_.ghost[std::clamp(d.id, 0, 3)][dir][anim]; break;
        }
        drawSprite(tex, cx, cy, size);
    }
}

/**
 * Tela de controles se menu.controlsPage; senao titulo, desfile animado, lista de opcoes com cursor e recorde.
 */
void GraphicsManager::drawMenu(const MenuInfo& m, long tick) {
    const float cx = m.width / 2.0f;

    if (m.controlsPage) {
        textCentered(cx, 90, "CONTROLS", 4, kYellow);
        const char* const lines[] = {"TILT - MOVE", "BUTTON A - NEXT OR PAUSE", "BUTTON B - SELECT",
                                     "A - NEXT OPTION", "B - CONFIRM"};
        float y = 190;
        for (const char* l : lines) {
            textCentered(cx, y, l, 2, kWhite);
            y += 44;
        }
        textCentered(cx, m.height - 60, "PRESS A OR B TO GO BACK", 2, kYellow);
        return;
    }

    // titulo
    textCentered(cx, 80, "MAZE", 6, kYellow);
    textCentered(cx, 140, "CHOMPER", 6, kYellow);

    // desfile animado: o jogador corre e os fantasmas vem atras
    const float span = m.width + 360.0f;
    const float lead = std::fmod(static_cast<float>(tick) * 3.0f, span) - 120.0f;
    const float rowY = 262.0f;
    const int anim = static_cast<int>((tick / 3) % 2);
    static const int kMouthCycle[6] = {0, 1, 2, 3, 2, 1};
    drawSprite(sprites_.player[kMouthCycle[(tick / 2) % 6]], lead, rowY, 32.0f, 0.0);
    for (int g = 0; g < 4; ++g)
        drawSprite(sprites_.ghost[g][3][anim], lead - 56.0f - static_cast<float>(g) * 40.0f, rowY, 32.0f);

    // opcoes
    float y = 340;
    for (int i = 0; i < static_cast<int>(m.items.size()); ++i) {
        const bool sel = (i == m.selected);
        const Color c = sel ? kYellow : kWhite;
        textCentered(cx, y, m.items[i], 3, c);
        if (sel) { // cursor
            const float tx = cx - textWidth(m.items[i], 3) / 2.0f - 28.0f;
            port_->fillTriangle({tx, y}, {tx, y + 21}, {tx + 16, y + 10.5f}, kYellow);
        }
        y += 56;
    }

    textCentered(cx, m.height - 78, "HIGH SCORE " + std::to_string(m.highScore), 2, kWhite);
    textCentered(cx, m.height - 40, "A - NEXT   B - SELECT", 1, kWhite);
}

/**
 * Escurece a tela e desenha um painel com borda, titulo PAUSED e as opcoes, destacando a selecionada.
 */
void GraphicsManager::drawPauseMenu(const MenuInfo& m) {
    const float cx = m.width / 2.0f;
    port_->fillRect(0, 0, m.width, m.height, Color{0, 0, 0, 170}); // escurece a partida

    const int n = static_cast<int>(m.items.size());
    const float panelW = 340.0f, panelH = 120.0f + static_cast<float>(n) * 52.0f;
    const float px = cx - panelW / 2.0f, py = (m.height - panelH) / 2.0f;
    port_->fillRect(px, py, panelW, panelH, Color{8, 8, 60, 255});
    const float t = 3;
    port_->fillRect(px, py, panelW, t, kWallEdge);
    port_->fillRect(px, py + panelH - t, panelW, t, kWallEdge);
    port_->fillRect(px, py, t, panelH, kWallEdge);
    port_->fillRect(px + panelW - t, py, t, panelH, kWallEdge);

    textCentered(cx, py + 24, "PAUSED", 4, kYellow);
    float y = py + 92;
    for (int i = 0; i < n; ++i) {
        const bool sel = (i == m.selected);
        textCentered(cx, y, m.items[i], 3, sel ? kYellow : kWhite);
        if (sel) {
            const float tx = cx - textWidth(m.items[i], 3) / 2.0f - 28.0f;
            port_->fillTriangle({tx, y}, {tx, y + 21}, {tx + 16, y + 10.5f}, kYellow);
        }
        y += 52;
    }
    textCentered(cx, py + panelH + 14, "A - NEXT   B - SELECT", 1, kWhite);
}

/**
 * Desenha pontuacao, recorde, nivel, icones de vidas e a mensagem (READY!/GAME OVER) conforme h.message.
 */
void GraphicsManager::drawHud(const HudInfo& h) {
    text(12, 6, "SCORE", 2, kWhite);
    text(12, 26, std::to_string(h.score), 2, kYellow);
    textCentered(h.width / 2.0f, 6, "HIGH", 2, kWhite);
    textCentered(h.width / 2.0f, 26, std::to_string(h.high), 2, kYellow);
    const std::string lvl = "LEVEL " + std::to_string(h.level);
    text(h.width - 12 - textWidth(lvl, 2), 6, lvl, 2, kWhite);

    for (int i = 0; i < h.lives; ++i)
        drawSprite(sprites_.player[2], 20.0f + static_cast<float>(i) * 30.0f, h.livesY, 30.0f);

    switch (h.message) {
        case HudMessage::Ready: textCentered(h.width / 2.0f, h.messageY, "READY!", 2, kYellow); break;
        case HudMessage::GameOver:
            textCentered(h.width / 2.0f, h.messageY - 6, "GAME OVER", 3, kRed);
            textCentered(h.width / 2.0f, h.messageY + 30, "B - NEW GAME   A - MENU", 1, kWhite);
            break;
        case HudMessage::None: break;
    }
}

// Tempo e atraso: delegados ao adapter.
std::uint32_t GraphicsManager::ticksMs() const { return port_->ticksMs(); }
void GraphicsManager::delayMs(std::uint32_t ms) { port_->delayMs(ms); }

} // namespace pac
