#include "game/Screen.hpp"

namespace pac {

// Reinicia o menu principal e muda a tela para Menu.
void Screen::openMenu() {
    std::lock_guard<IMutex> lk(*mutex_);
    openMenuLocked();
}

void Screen::openMenuLocked() {
    menu_.reset();
    showControls_ = false;
    phase_ = GamePhase::Menu;
}

// Reinicia o menu de pausa, guarda Ready/Playing e muda para Paused.
void Screen::openPause() {
    std::lock_guard<IMutex> lk(*mutex_);
    pauseMenu_.reset();
    phaseBeforePause_ = phase_.load(); // Ready ou Playing
    phase_ = GamePhase::Paused;
}

// Menus: botao A avanca a selecao, botao B confirma.
ScreenAction Screen::handleMenuInput(InputAction a) {
    std::lock_guard<IMutex> lk(*mutex_);
    if (showControls_) { // tela de controles: qualquer botao volta
        if (a == InputAction::ButtonA || a == InputAction::ButtonB) showControls_ = false;
        return ScreenAction::None;
    }
    switch (a) {
        case InputAction::ButtonA: menu_.move(1); break;
        case InputAction::ButtonB:
            switch (menu_.selected()) {
                case 0: return ScreenAction::NewGame; // PLAY
                case 1: showControls_ = true; break;  // CONTROLS
                default: return ScreenAction::Quit;   // QUIT
            }
            break;
        default: break; // a inclinacao nao faz nada nos menus
    }
    return ScreenAction::None;
}

// Pausa: A avanca a selecao; B executa RESUME, RESTART, MAIN MENU ou QUIT.
ScreenAction Screen::handlePauseInput(InputAction a) {
    std::lock_guard<IMutex> lk(*mutex_);
    switch (a) {
        case InputAction::ButtonA: pauseMenu_.move(1); break;
        case InputAction::ButtonB:
            switch (pauseMenu_.selected()) {
                case 0: resume(); break;              // RESUME
                case 1: return ScreenAction::NewGame; // RESTART
                case 2: openMenuLocked(); break;            // MAIN MENU
                default: return ScreenAction::Quit;   // QUIT
            }
            break;
        default: break;
    }
    return ScreenAction::None;
}

// ISR dos botoes: pausa de forma atomica se Playing/Ready; retorna true se pausou.
bool Screen::pauseIfRunning() { // contexto de ISR
    GamePhase p = phase_.load();
    if (p != GamePhase::Playing && p != GamePhase::Ready) return false; // nao esta rodando
    phaseBeforePause_ = p;
    pauseMenuStale_ = true;
    return phase_.compare_exchange_strong(p, GamePhase::Paused); // false: o estado mudou no meio
}

// Se a ISR pausou, zera o menu de pausa (feito na thread do jogo, nao na ISR).
void Screen::applyPendingPause() {
    std::lock_guard<IMutex> lk(*mutex_);
    if (pauseMenuStale_.exchange(false)) pauseMenu_.reset();
}

void Screen::setTimer(int ticks) {
    std::lock_guard<IMutex> lk(*mutex_);
    timer_ = ticks;
}

int Screen::timer() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return timer_;
}

bool Screen::tickTimer() {
    std::lock_guard<IMutex> lk(*mutex_);
    return --timer_ <= 0;
}

void Screen::tickMenu() {
    std::lock_guard<IMutex> lk(*mutex_);
    ++menuTick_;
}

Menu Screen::menu() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return menu_;
}

Menu Screen::pauseMenu() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return pauseMenu_;
}

bool Screen::showControls() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return showControls_;
}

long Screen::menuTick() const {
    std::lock_guard<IMutex> lk(*mutex_);
    return menuTick_;
}

} // namespace pac
