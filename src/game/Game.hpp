#pragma once
// Orquestra o jogo: fases, pontuacao e colisoes.
// Nao desenha: publica o estado atual no recurso compartilhado (SharedGameState), do qual so o
// Game escreve; as entidades e o GraphicsManager apenas leem.
//
// Threads: o jogo e feito de tarefas escalonadas pelo IThreadAdapter. A thread de UI chama
// handleInput/update/commit para gerenciar as telas (menu, pausa, pronto, morte, vitoria, fim de jogo) e
// dorme com o jogo rodando. Cada entidade (jogador, 4 fantasmas) e uma tarefa periodica: no proprio
// periodo ela decide o movimento, altera o mapa compartilhado, aplica as regras e publica o estado.
#include <atomic>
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
#include "game/SharedMaze.hpp"
#include "game/GameState.hpp"
#include "graphics/GraphicsManager.hpp"
#include "input/InputManager.hpp"
#include "ports/IThreadAdapter.hpp"
#include "threading/Priorities.hpp"

namespace pac {

class Game {
public:
    static constexpr int CELL = 20;
    static constexpr int HUD_TOP = 48;
    static constexpr int HUD_BOTTOM = 32;
    static constexpr int MIN_WINDOW_W = 560; // janela minima (menus); mapas maiores ampliam
    static constexpr int MIN_WINDOW_H = 700;

    // Biblioteca de mapas ja carregados de arquivos (>= 1). A cada fase um deles e sorteado.
    // `direction`: entrada de inclinacao lida diretamente pelo jogador (deve viver mais que o Game).
    // `threads`: sistema de threads (simulado no PC, FreeRTOS na Black Pill); deve viver mais que o Game.
    Game(std::vector<Maze> mazes, const DesiredDirection* direction, IThreadAdapter& threads);
    ~Game();

    int windowWidth() const;
    int windowHeight() const;

    void handleInput(InputAction action);
    void update();                                        // avanca um passo logico
    // Publica o estado (SharedGameState para as entidades + quadro para a thread grafica). O mapa NAO vai
    // no quadro: o GraphicsManager o coleta sozinho via map(). Chamado pela thread de UI; as tarefas das
    // entidades publicam sozinhas depois de cada passo.
    void commit();
    StateQueue& frames() { return frames_; }
    // Estado visual de cada entidade (0 = jogador, 1..4 = fantasmas). Cada entidade escreve so no seu;
    // o gerenciador grafico le. Os ponteiros valem pela vida do Game (sobrevivem a troca de fase).
    std::vector<const IDrawable*> entityViews() const;
    IThreadAdapter& threads() { return threads_; }
    const IMapProvider& map() const { return maze_; } // o gerenciador grafico coleta o mapa por aqui
    // ISR dos botoes: se o jogo esta rodando (Ready/Playing), muda o estado para Paused e devolve true;
    // caso contrario devolve false e a ISR enfileira a acao. Sem bloqueio nem alocacao.
    bool pauseIfRunning();
    const SharedGameState& sharedState() const { return shared_; } // acesso somente leitura
    bool isRunning() const { return running_.load(); }
    void requestQuit() { running_ = false; wakeUi(); }
    bool playing() const { return state_.load() == GamePhase::Playing; } // true = a thread de UI pode dormir
    // Thread de UI (menus, pausa, fim de jogo...): dorme enquanto o jogo roda e e acordada quando o estado
    // muda ou chega uma acao (wake e seguro de ISR). Registrada por quem criou a thread.
    void setUiThread(IThread* t) { ui_ = t; }
    void wakeUi() { if (IThread* t = ui_.load()) t->wake(); }
    std::uint32_t tickMs() const;                         // duracao do passo logico

private:
    void handleMenuInput(InputAction action);
    void handlePauseInput(InputAction action);
    void openMenu();
    void openPause();
    void applyPendingPause();          // thread do jogo: zera o menu de pausa se a ISR pausou
    bool goTo(GamePhase from, GamePhase to); // from -> to so se o estado ainda for `from` (a ISR pode ter pausado)
    void newGame();
    void startLevel();                // sorteia um mapa e comeca a fase
    void pickMaze();                  // sorteia o mapa (evita repetir o anterior)
    void buildEntities();             // cria jogador/fantasmas nas posicoes do mapa atual
    void resetEntities();             // reposiciona todos (apos morrer / novo nivel)
    void checkCollisions();
    void addScore(int pts);
    void powerUp();
    std::uint32_t entityCycle(std::size_t i); // um passo da entidade i (tarefa dela, escalonada pelo adapter)
    void afterStep(std::size_t i, const Move& m); // regras apos o passo de uma entidade (com rules_ travado)
    void commitLocked();
    float periodOf(std::size_t i) const; // tempo entre execucoes da entidade i (ms)
    std::shared_ptr<const GameState> buildState() const;
    static std::vector<std::unique_ptr<SharedEntityState>> makeViews(IThreadAdapter& threads);

    IThreadAdapter& threads_;         // primeiro: os recursos abaixo criam seus mutexes por ele
    SharedGameState shared_{threads_}; // recurso compartilhado: so este Game escreve
    StateQueue frames_{threads_};                   // quadros prontos para a thread grafica
    static constexpr std::size_t kEntities = 5;     // jogador + 4 fantasmas
    std::vector<std::unique_ptr<SharedEntityState>> views_{makeViews(threads_)}; // um por entidade
    Menu menu_{{"PLAY", "CONTROLS", "QUIT"}};
    Menu pauseMenu_{{"RESUME", "RESTART", "MAIN MENU", "QUIT"}};
    bool showControls_{false};
    long menuTick_{0};
    std::vector<Maze> mazes_;         // biblioteca de mapas
    int currentMaze_{-1};
    std::mt19937 rng_{std::random_device{}()};
    SharedMaze maze_{threads_};           // mapa em jogo: recurso compartilhado (mutex), todas as entidades alteram
    std::unique_ptr<Player> player_;
    std::vector<std::unique_ptr<Ghost>> ghosts_;
    const DesiredDirection* direction_; // entrada lida direto pelo jogador
    std::vector<Entity*> entities_;   // visao polimorfica de todos

    // state_ e atomico: a ISR dos botoes le o estado e, se o jogo esta rodando, muda para Paused.
    // As transicoes da thread do jogo que podem concorrer com isso usam compare-exchange (ver goTo()).
    std::atomic<GamePhase> state_{GamePhase::Menu};
    std::atomic<GamePhase> stateBeforePause_{GamePhase::Playing};
    std::atomic<bool> pauseMenuStale_{false}; // a ISR pausou: a thread do jogo zera o menu de pausa
    int timer_{0};
    int score_{0}, high_{0}, lives_{2}, level_{1};
    long tick_{0};
    Difficulty diff_{Difficulty::forLevel(1)};
    int frightTimer_{0}, combo_{0}, modeTimer_{0};
    bool scatter_{true};
    std::atomic<bool> running_{true};

    // Concorrencia: cada entidade e uma tarefa periodica do escalonador (periodo = tempo entre execucoes,
    // maior = mais lenta). rules_ serializa tudo que mexe nas regras/entidades: o passo de cada entidade
    // e as acoes da thread de UI.
    std::unique_ptr<IMutex> rules_{threads_.createMutex()};
    std::atomic<IThread*> ui_{nullptr};
    std::atomic<bool> shutdown_{false};
    std::vector<std::unique_ptr<IThread>> entityThreads_; // por ultimo: juntadas antes do resto ser destruido
};

} // namespace pac
