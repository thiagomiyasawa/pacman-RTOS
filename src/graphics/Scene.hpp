#pragma once
// Tipos que o jogo usa para DESCREVER a cena. O GraphicsManager le essas
// descricoes e decide sprites, posicoes em pixels e animacoes.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pac {

// Fases da partida (usadas pela cena para decidir o que desenhar).
enum class GamePhase { Menu, Ready, Playing, Dying, Won, Paused, GameOver };

// Tipo de sprite de uma entidade.
enum class SpriteKind { Player, Ghost, GhostScared, GhostEyes };

// Estado visual de uma entidade (coordenadas em celulas da grade).
struct DrawInfo {
    SpriteKind kind{SpriteKind::Player};
    int id{0};                 // qual fantasma (0..3); ignorado para o jogador
    int x{0}, y{0};            // celula atual
    int prevX{0}, prevY{0};    // celula de onde o ultimo movimento partiu (para interpolar)
    int dx{0}, dy{0};          // direcao
    // Interpolacao: o movimento comecou em (prevX,prevY) no instante moveStartUs e dura periodUs
    // (= tempo entre execucoes da entidade; maior = mais lenta). Tempo em us do steady_clock.
    std::int64_t moveStartUs{0};
    float periodUs{1.0f};
};

// Tudo que pode ser desenhado como sprite implementa isto.
class IDrawable {
public:
    virtual ~IDrawable() = default;
    /**
     * Retorno: estado visual atual da entidade.
     */
    virtual DrawInfo drawInfo() const = 0;
};

// Fonte de tiles do labirinto.
class ITileSource {
public:
    virtual ~ITileSource() = default;
    /**
     * Retorno: largura do labirinto em celulas.
     */
    virtual int tileWidth() const = 0;
    /**
     * Retorno: altura do labirinto em celulas.
     */
    virtual int tileHeight() const = 0;
    /**
     * Parametro x, y: celula.
     * Retorno: caractere do tile ('#' parede, '.' ponto, 'o' pastilha, '-' porta, ' ' vazio).
     */
    virtual char tile(int x, int y) const = 0; // '#', '.', 'o', '-', ' '
};

// Fornece o estado ATUAL do mapa a quem desenha. O GraphicsManager chama snapshot() sozinho, na
// propria thread, a cada quadro: a copia e consistente e o Game nao precisa publicar o mapa.
class IMapProvider {
public:
    virtual ~IMapProvider() = default;
    /**
     * Retorno: copia consistente do estado atual do mapa.
     */
    virtual std::shared_ptr<const ITileSource> snapshot() const = 0;
};

// Dados do quadro atual.
struct FrameInfo {
    GamePhase phase{GamePhase::Ready};
    std::int64_t nowUs{0};     // instante do desenho (a thread grafica preenche): base da interpolacao
    long tick{0};
    float cell{20.0f};         // tamanho da celula em pixels
    float originX{0.0f};       // deslocamento horizontal do labirinto
    float originY{0.0f};       // deslocamento vertical do labirinto
    int frightTimer{0};        // passos restantes do efeito das pastilhas
    float deathProgress{0.0f}; // 0..1 durante a animacao de morte
};

// Mensagem central exibida pelo HUD.
enum class HudMessage { None, Ready, GameOver };

// Dados do HUD (placar, nivel, vidas e mensagem).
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
