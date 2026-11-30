#pragma once
// Tipos que o jogo usa para DESCREVER a cena. O GraphicsManager le essas
// descricoes e decide sprites, posicoes em pixels e animacoes.
#include <cstdint>
#include <string>
#include <vector>

namespace pac {

enum class GamePhase { Menu, Ready, Playing, Dying, Won, Paused, GameOver };

enum class SpriteKind { Player, Ghost, GhostScared, GhostEyes };

// Estado visual de uma entidade (coordenadas em celulas da grade).
struct DrawInfo {
    SpriteKind kind{SpriteKind::Player};
    int id{0};                 // qual fantasma (0..3); ignorado para o jogador
    int x{0}, y{0};            // celula atual
    int prevX{0}, prevY{0};    // celula no passo anterior (para interpolar)
    int dx{0}, dy{0};          // direcao
};

// Tudo que pode ser desenhado como sprite implementa isto.
class IDrawable {
public:
    virtual ~IDrawable() = default;
    virtual DrawInfo drawInfo() const = 0;
};

// Fonte de tiles do labirinto.
class ITileSource {
public:
    virtual ~ITileSource() = default;
    virtual int tileWidth() const = 0;
    virtual int tileHeight() const = 0;
    virtual char tile(int x, int y) const = 0; // '#', '.', 'o', '-', ' '
};

// Dados do quadro atual.
struct FrameInfo {
    GamePhase phase{GamePhase::Ready};
    float alpha{1.0f};         // interpolacao entre passos logicos (so vale em Playing)
    long tick{0};
    float cell{20.0f};         // tamanho da celula em pixels
    float originX{0.0f};       // deslocamento horizontal do labirinto
    float originY{0.0f};       // deslocamento vertical do labirinto
    int frightTimer{0};        // passos restantes do efeito das pastilhas
    float deathProgress{0.0f}; // 0..1 durante a animacao de morte
};

enum class HudMessage { None, Ready, GameOver };

struct HudInfo {
    int score{0}, high{0}, level{1}, lives{0};
    float width{0};            // largura da janela
    float livesY{0};           // y onde desenhar os icones de vida
    float messageY{0};         // y das mensagens centrais
    HudMessage message{HudMessage::None};
};

// Dados do menu principal.
struct MenuInfo {
    std::vector<std::string> items;
    int selected{0};
    bool controlsPage{false};  // true: mostra a tela de controles em vez da lista
    int highScore{0};
    float width{0}, height{0}; // tamanho da janela
};

} // namespace pac
