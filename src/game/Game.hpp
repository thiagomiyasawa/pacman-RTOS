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
#include <vector>

#include "game/Difficulty.hpp"
#include "game/Maze.hpp"
#include "game/Menu.hpp"
#include "game/SharedMaze.hpp"
#include "game/GameState.hpp"
#include "graphics/GraphicsManager.hpp"
#include "input/InputManager.hpp"
#include "ports/IRandomAdapter.hpp"
#include "ports/IThreadAdapter.hpp"
#include "threading/characters/AmbushThread.hpp"
#include "threading/characters/ChaserThread.hpp"
#include "threading/characters/EntityThread.hpp"
#include "threading/characters/GhostThread.hpp"
#include "threading/characters/FlankThread.hpp"
#include "threading/characters/PlayerThread.hpp"
#include "threading/Priorities.hpp"
#include "threading/characters/ShyThread.hpp"

namespace pac {

/**
 * Orquestrador do jogo: maquina de estados (menu, pausa, fases), regras, pontuacao e colisoes.
 */
class Game {
public:
    // Constantes de layout (pixels): tamanho da celula, alturas dos HUDs e janela minima.
    static constexpr int CELL = 20;
    static constexpr int HUD_TOP = 48;
    static constexpr int HUD_BOTTOM = 32;
    static constexpr int MIN_WINDOW_W = 560; // janela minima (menus); mapas maiores ampliam
    static constexpr int MIN_WINDOW_H = 700;

    // Construtor: prepara um novo jogo, abre o menu e cria uma tarefa periodica por entidade.
    // Biblioteca de mapas ja carregados de arquivos (>= 1). A cada fase um deles e sorteado.
    // `direction`: entrada de inclinacao lida diretamente pelo jogador (deve viver mais que o Game).
    // `threads`: sistema de threads (simulado no PC, FreeRTOS na Black Pill); deve viver mais que o Game.
    // `random`: fonte de numeros aleatorios (sorteio de mapa e fantasmas); deve viver mais que o Game.
    Game(std::vector<Maze> mazes, const DesiredDirection* direction, IThreadAdapter& threads, IRandomAdapter& random);
    /** Destrutor: sinaliza o encerramento e junta as tarefas das entidades. */
    ~Game();

    /** Retorno: largura da janela em pixels (cabe no maior mapa da biblioteca). */
    int windowWidth() const;
    /** Retorno: altura da janela em pixels (mapa + HUDs, no maior mapa da biblioteca). */
    int windowHeight() const;

    /**
     * Trata uma acao de entrada (botoes/sair) conforme a tela atual. Thread de UI; trava rules_.
     *
     * Parametro action: acao recebida do InputManager.
     */
    void handleInput(InputAction action);
    /** Avanca um passo logico das telas (menu, pronto, morte, vitoria). Thread de UI; com o jogo rodando nao faz nada. */
    void update();
    // Publica o estado (SharedGameState para as entidades + quadro para a thread grafica). O mapa NAO vai
    // no quadro: o GraphicsManager o coleta sozinho via map(). Chamado pela thread de UI; as tarefas das
    // entidades publicam sozinhas depois de cada passo.
    void commit();
    /** Retorno: fila de quadros consumida pela thread grafica. */
    StateQueue& frames() { return frames_; }
    // Estado visual de cada entidade (0 = jogador, 1..4 = fantasmas). Cada entidade escreve so no seu;
    // o gerenciador grafico le. Os ponteiros valem pela vida do Game (sobrevivem a troca de fase).
    // Retorno: vetor com um IDrawable por entidade.
    std::vector<const IDrawable*> entityViews() const;
    /** Retorno: adapter de threads usado pelo jogo. */
    IThreadAdapter& threads() { return threads_; }
    /** Retorno: provedor do mapa em jogo (o gerenciador grafico coleta o mapa por aqui). */
    const IMapProvider& map() const { return maze_; } // o gerenciador grafico coleta o mapa por aqui
    // ISR dos botoes: se o jogo esta rodando (Ready/Playing), muda o estado para Paused e devolve true;
    // caso contrario devolve false e a ISR enfileira a acao. Sem bloqueio nem alocacao.
    // Retorno: true se pausou; false se nao estava rodando (ou o estado mudou no meio).
    bool pauseIfRunning();
    /** Retorno: estado compartilhado do jogo (somente leitura). */
    const SharedGameState& sharedState() const { return shared_; } // acesso somente leitura
    /** Retorno: false depois que o jogo pediu para encerrar. */
    bool isRunning() const { return running_.load(); }
    /** Pede o encerramento do jogo e acorda a thread de UI. */
    void requestQuit() { running_ = false; wakeUi(); }
    /** Retorno: true se esta em Playing (a thread de UI pode dormir). */
    bool playing() const { return state_.load() == GamePhase::Playing; } // true = a thread de UI pode dormir
    // Thread de UI (menus, pausa, fim de jogo...): dorme enquanto o jogo roda e e acordada quando o estado
    // muda ou chega uma acao (wake e seguro de ISR). Registrada por quem criou a thread.
    // Parametro t: thread de UI a acordar (pode ser nullptr).
    void setUiThread(IThread* t) { ui_ = t; }
    /** Acorda a thread de UI, se registrada (seguro de ISR). */
    void wakeUi() { if (IThread* t = ui_.load()) t->wake(); }
    /** Retorno: duracao do passo logico em ms (da dificuldade atual). */
    std::uint32_t tickMs() const;

private:
    // O passo de cada entidade vive na thread dela (threading/characters); estas classes usam o estado interno.
    friend class EntityThread;
    friend class PlayerThread;

    /** Entrada no menu principal (A avanca a selecao, B confirma). Parametro action: acao recebida. */
    void handleMenuInput(InputAction action);
    /** Entrada no menu de pausa (A avanca a selecao, B confirma). Parametro action: acao recebida. */
    void handlePauseInput(InputAction action);
    /** Vai para o menu principal (zera a selecao e a tela de controles). */
    void openMenu();
    /** Entra em pausa guardando o estado anterior (Ready ou Playing). */
    void openPause();
    void applyPendingPause();          // thread do jogo: zera o menu de pausa se a ISR pausou
    // Parametro from: estado esperado. Parametro to: novo estado.
    // Retorno: true se a transicao ocorreu (estado ainda era `from`).
    bool goTo(GamePhase from, GamePhase to); // from -> to so se o estado ainda for `from` (a ISR pode ter pausado)
    /** Zera pontos, vidas e fase e comeca a fase 1. */
    void newGame();
    void startLevel();                // sorteia um mapa e comeca a fase
    void pickMaze();                  // sorteia o mapa (evita repetir o anterior)
    void buildEntities();             // configura jogador/fantasmas com as posicoes e regras do mapa atual
    void resetEntities();             // reposiciona todos (apos morrer / novo nivel)
    /** Verifica colisoes jogador x fantasmas: fantasma assustado e comido (pontua em combo); senao o jogador morre. */
    void checkCollisions();
    /** Soma pontos e atualiza o recorde. Parametro pts: pontos a somar. */
    void addScore(int pts);
    /** Efeito da pastilha de poder: assusta todos os fantasmas e zera o combo. */
    void powerUp();
    /** Publica o estado (shared_ e frames_); exige rules_ ja travado. */
    void commitLocked();
    // Parametro i: indice da entidade. Retorno: periodo em ms (base da dificuldade / speedFactor da entidade).
    /** Cria um fantasma do tipo T (indice = tamanho atual), guarda-o em entityThreads_ e o devolve. */
    template <class T> GhostThread* addGhost() {
        auto g = std::make_unique<T>(*this, random_);
        GhostThread* raw = g.get();
        entityThreads_.push_back(std::move(g));
        return raw;
    }
    float periodOf(std::size_t i) const; // tempo entre execucoes da entidade i (ms)
    /** Retorno: instantanea imutavel do estado atual (menu ou partida) para leitores e desenho. */
    std::shared_ptr<const GameState> buildState() const;
    /** Cria um SharedEntityState por entidade. Parametro threads: adapter para os mutexes. Retorno: vetor de estados. */
    static std::vector<std::unique_ptr<SharedEntityState>> makeViews(IThreadAdapter& threads);

    IThreadAdapter& threads_;         // primeiro: os recursos abaixo criam seus mutexes por ele
    IRandomAdapter& random_;          // fabrica de geradores (cada fantasma cria o seu)
    std::unique_ptr<IRandom> rng_{random_.create()}; // gerador proprio do Game (sorteio de mapa)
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
    SharedMaze maze_{threads_};           // mapa em jogo: recurso compartilhado (mutex), todas as entidades alteram
    PlayerThread* player_{nullptr};      // personagens: cada um e entidade + thread (dono: entityThreads_)
    std::vector<GhostThread*> ghosts_;
    const DesiredDirection* direction_; // entrada lida direto pelo jogador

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
    std::vector<std::unique_ptr<EntityThread>> entityThreads_; // personagens (entidade + thread); por ultimo: juntados antes do resto
};

} // namespace pac
