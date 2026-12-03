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
#include "game/EntityManager.hpp"
#include "game/Level.hpp"
#include "game/Maze.hpp"
#include "game/Menu.hpp"
#include "game/Screen.hpp"
#include "game/SharedMaze.hpp"
#include "game/GameState.hpp"
#include "graphics/GraphicsManager.hpp"
#include "input/InputManager.hpp"
#include "ports/IRandomAdapter.hpp"
#include "ports/IThreadAdapter.hpp"
#include "threading/Priorities.hpp"

namespace pac {

/**
 * Orquestrador do jogo: maquina de estados (menu, pausa, fases), regras, pontuacao e colisoes.
 */
class Game {
public:
    // Constantes de layout (pixels): tamanho da celula, alturas dos HUDs e janela minima.
    static constexpr int CELL = Level::CELL;
    static constexpr int HUD_TOP = Level::HUD_TOP;
    static constexpr int HUD_BOTTOM = Level::HUD_BOTTOM;
    static constexpr int MIN_WINDOW_W = Level::MIN_WINDOW_W;
    static constexpr int MIN_WINDOW_H = Level::MIN_WINDOW_H;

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
    // Chamado pela thread do jogo a cada ciclo: COLETA o que a tela precisa (estado, copia do mapa e o
    // estado visual de cada entidade), publica o estado e POSTA o quadro completo na fila (frames()). As
    // tarefas das entidades so atualizam o SharedGameState depois de cada passo; nao postam quadros.
    void commit();
    /** Retorno: fila de quadros consumida pela thread grafica. */
    StateQueue& frames() { return frames_; }
    /** Retorno: adapter de threads usado pelo jogo. */
    IThreadAdapter& threads() { return threads_; }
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
    bool playing() const { return screen_.is(GamePhase::Playing); } // true = a thread de UI pode dormir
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

    /** Executa o que a tela pediu (novo jogo, sair). Parametro action: pedido devolvido pela Screen. */
    void apply(ScreenAction action);
    /** Zera pontos, vidas e fase e comeca a fase 1. */
    void newGame();
    void startLevel(int number);                // inicia a fase em level_ (mapa + dificuldade) e posiciona as entidades
    void resetEntities();             // reposiciona todos (apos morrer / novo nivel)
    /** Verifica colisoes jogador x fantasmas: fantasma assustado e comido (pontua em combo); senao o jogador morre. */
    void checkCollisions();
    /** Soma pontos e atualiza o recorde. Parametro pts: pontos a somar. */
    void addScore(int pts);
    /** Efeito da pastilha de poder: assusta todos os fantasmas e zera o combo. */
    void powerUp();
    /** Publica o estado so no shared_ (leitura das entidades); exige rules_ ja travado. */
    void commitLocked();
    /** Retorno: instantanea imutavel do estado atual (menu ou partida) para leitores e desenho. */
    std::shared_ptr<GameState> buildState() const;
    IThreadAdapter& threads_;         // primeiro: os recursos abaixo criam seus mutexes por ele
    SharedGameState shared_{threads_}; // recurso compartilhado: so este Game escreve
    StateQueue frames_{threads_};                   // quadros prontos para a thread grafica
    Screen screen_{threads_};                 // tela atual, menus, temporizador de telas e pausa pela ISR
    Level level_;                     // fase atual: biblioteca de mapas, mapa em jogo, numero e dificuldade

    int score_{0}, high_{0}, lives_{2};
    long tick_{0};
    int frightTimer_{0}, combo_{0}, modeTimer_{0};
    bool scatter_{true};
    std::atomic<bool> running_{true};

    // Concorrencia: cada entidade e uma tarefa periodica do escalonador (periodo = tempo entre execucoes,
    // maior = mais lenta). rules_ serializa tudo que mexe nas regras/entidades: o passo de cada entidade
    // e as acoes da thread de UI.
    std::unique_ptr<IMutex> rules_{threads_.createMutex()};
    std::atomic<IThread*> ui_{nullptr};
    std::atomic<bool> shutdown_{false};
    EntityManager entities_;          // personagens (entidade + thread); por ultimo: juntados antes do resto
};

} // namespace pac
