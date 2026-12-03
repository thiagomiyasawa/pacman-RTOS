#pragma once
// Tela (screen): agrupa a mudanca e o controle das telas do jogo.
//   - tela atual (menu, pronto, jogando, morte, vitoria, pausa, fim de jogo) e transicoes;
//   - menu principal e menu de pausa (selecao, tela de controles);
//   - temporizador das telas transitorias (pronto, morte, vitoria) e animacao do menu;
//   - pausa vinda da ISR dos botoes.
// Concorrencia: a tela atual (phase_) e atomica porque a ISR dos botoes a le/muda sem bloquear. O resto
// (menus, tela de controles, temporizador, animacao) fica sob um mutex proprio (lock folha), nunca tocado
// pela ISR; por isso os getters devolvem COPIAS. pauseIfRunning() continua sem mutex.
// Nao conhece pontos, vidas nem fase: o que depende disso e devolvido ao Game como ScreenAction.
#include <atomic>
#include <memory>
#include <mutex>

#include "game/Menu.hpp"
#include "graphics/Scene.hpp"
#include "input/InputManager.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

/** Pedido que uma tela faz ao Game apos tratar uma entrada. */
enum class ScreenAction { None, NewGame, Quit };

class Screen {
public:
    /** Construtor. Parametro threads: adapter usado para criar o mutex. */
    explicit Screen(IThreadAdapter& threads) : mutex_(threads.createMutex()) {}

    /** Retorno: tela atual. Seguro de qualquer thread/ISR. */
    GamePhase phase() const { return phase_.load(); }
    /** Retorno: true se a tela atual e `p`. */
    bool is(GamePhase p) const { return phase_.load() == p; }
    /** Muda para a tela `p` sem condicao. */
    void set(GamePhase p) { phase_ = p; }
    // Transicao atomica (compare-exchange): so ocorre se a tela ainda for `from` (a ISR pode ter pausado).
    // Retorno: true se a transicao ocorreu.
    bool goTo(GamePhase from, GamePhase to) { return phase_.compare_exchange_strong(from, to); }

    /** Vai para o menu principal (zera a selecao e a tela de controles). */
    void openMenu();
    /** Entra em pausa guardando a tela anterior (Ready ou Playing). */
    void openPause();
    /** Sai da pausa voltando a tela anterior. */
    void resume() { phase_ = phaseBeforePause_.load(); }

    /** Entrada no menu principal (A avanca a selecao, B confirma). Retorno: o que o Game deve fazer. */
    ScreenAction handleMenuInput(InputAction a);
    /** Entrada no menu de pausa (A avanca, B confirma; RESTART vira NewGame). Retorno: o que o Game deve fazer. */
    ScreenAction handlePauseInput(InputAction a);

    // ISR dos botoes: pausa de forma atomica se Ready/Playing. Retorno: true se pausou (sem bloqueio nem alocacao).
    bool pauseIfRunning();
    /** Thread do jogo: zera o menu de pausa se a ISR pausou. */
    void applyPendingPause();

    /** Define o temporizador da tela transitoria (em passos de UI). */
    void setTimer(int ticks);
    /** Retorno: passos restantes do temporizador. */
    int timer() const;
    /** Avanca um passo do temporizador. Retorno: true se expirou. */
    bool tickTimer();
    /** Avanca a animacao do menu principal. */
    void tickMenu();

    /** Retorno: copia do menu principal (itens e selecao consistentes entre si). */
    Menu menu() const;
    /** Retorno: copia do menu de pausa. */
    Menu pauseMenu() const;
    bool showControls() const;
    long menuTick() const;

private:
    /** Corpo de openMenu() (mutex_ ja travado). */
    void openMenuLocked();

    // phase_ e atomico: a ISR dos botoes le a tela e, se o jogo esta rodando, muda para Paused.
    std::atomic<GamePhase> phase_{GamePhase::Menu};
    std::atomic<GamePhase> phaseBeforePause_{GamePhase::Playing};
    std::atomic<bool> pauseMenuStale_{false}; // a ISR pausou: a thread do jogo zera o menu de pausa
    mutable std::unique_ptr<IMutex> mutex_; // protege tudo abaixo (menus, controles, animacao, temporizador)
    Menu menu_{{"PLAY", "CONTROLS", "QUIT"}};
    Menu pauseMenu_{{"RESUME", "RESTART", "MAIN MENU", "QUIT"}};
    bool showControls_{false};
    long menuTick_{0};
    int timer_{0};
};

} // namespace pac
