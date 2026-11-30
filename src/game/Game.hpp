#pragma once
// Orquestra o jogo: fases, pontuacao e colisoes.
// Nao desenha: monta as descricoes (FrameInfo, HudInfo, entidades) e entrega ao GraphicsManager.
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

#include "game/Difficulty.hpp"
#include "game/Entity.hpp"
#include "game/Ghost.hpp"
#include "game/Maze.hpp"
#include "game/Menu.hpp"
#include "game/Player.hpp"
#include "graphics/GraphicsManager.hpp"
#include "input/InputManager.hpp"

namespace pac {

class Game {
public:
    static constexpr int CELL = 20;
    static constexpr int HUD_TOP = 48;
    static constexpr int HUD_BOTTOM = 32;
    static constexpr int MIN_WINDOW_W = 560; // janela minima (menus); mapas maiores ampliam
    static constexpr int MIN_WINDOW_H = 700;

    // Biblioteca de mapas ja carregados de arquivos (>= 1). A cada fase um deles e sorteado.
    explicit Game(std::vector<Maze> mazes);

    int windowWidth() const;
    int windowHeight() const;

    void handleInput(InputAction action);
    void update();                                        // avanca um passo logico
    void render(GraphicsManager& gfx, float alpha) const; // alpha: interpolacao entre passos
    bool isRunning() const { return running_; }
    std::uint32_t tickMs() const;                         // duracao do passo logico

private:
    void handleMenuInput(InputAction action);
    void handlePauseInput(InputAction action);
    void openMenu();
    void openPause();
    void newGame();
    void startLevel();                // sorteia um mapa e comeca a fase
    void pickMaze();                  // sorteia o mapa (evita repetir o anterior)
    void buildEntities();             // cria jogador/fantasmas nas posicoes do mapa atual
    void resetEntities();             // reposiciona todos (apos morrer / novo nivel)
    void checkCollisions();
    void addScore(int pts);
    void powerUp();

    Menu menu_{{"PLAY", "CONTROLS", "QUIT"}};
    Menu pauseMenu_{{"RESUME", "RESTART", "MAIN MENU", "QUIT"}};
    bool showControls_{false};
    long menuTick_{0};
    std::vector<Maze> mazes_;         // biblioteca de mapas
    int currentMaze_{-1};
    std::mt19937 rng_{std::random_device{}()};
    Maze maze_;                       // mapa em jogo (copia do sorteado)
    std::unique_ptr<Player> player_;
    std::vector<std::unique_ptr<Ghost>> ghosts_;
    std::vector<Entity*> entities_;   // visao polimorfica de todos

    GamePhase state_{GamePhase::Menu};
    GamePhase stateBeforePause_{GamePhase::Playing};
    int timer_{0};
    int score_{0}, high_{0}, lives_{2}, level_{1};
    long tick_{0};
    Difficulty diff_{Difficulty::forLevel(1)};
    float ghostAcc_{0.0f};            // acumulador da velocidade dos fantasmas
    int frightTimer_{0}, combo_{0}, modeTimer_{0};
    bool scatter_{true};
    bool running_{true};
};

} // namespace pac
