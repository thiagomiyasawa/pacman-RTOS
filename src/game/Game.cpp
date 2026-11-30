#include "game/Game.hpp"

#include <algorithm>

namespace pac {

namespace {

constexpr int kDeathTicks = 24;

constexpr Color kBlack{0, 0, 0, 255};

} // namespace

Game::Game(std::vector<Maze> mazes) : mazes_(std::move(mazes)) {
    newGame();
    openMenu();
}

// A janela cabe no maior mapa da biblioteca; os menores ficam centralizados.
int Game::windowWidth() const {
    int w = MIN_WINDOW_W;
    for (const Maze& m : mazes_) w = std::max(w, m.width() * CELL);
    return w;
}

int Game::windowHeight() const {
    int h = MIN_WINDOW_H;
    for (const Maze& m : mazes_) h = std::max(h, m.height() * CELL + HUD_TOP + HUD_BOTTOM);
    return h;
}

std::uint32_t Game::tickMs() const {
    return static_cast<std::uint32_t>(diff_.tickMs);
}

void Game::openMenu() {
    menu_.reset();
    showControls_ = false;
    state_ = GamePhase::Menu;
}

void Game::openPause() {
    pauseMenu_.reset();
    stateBeforePause_ = state_; // Ready ou Playing
    state_ = GamePhase::Paused;
}

// Menus: botao A avanca a selecao, botao B confirma.
void Game::handleMenuInput(InputAction a) {
    if (showControls_) { // tela de controles: qualquer botao volta
        if (a == InputAction::ButtonA || a == InputAction::ButtonB) showControls_ = false;
        else if (a == InputAction::Quit) running_ = false;
        return;
    }
    switch (a) {
        case InputAction::ButtonA: menu_.move(1); break;
        case InputAction::ButtonB:
            switch (menu_.selected()) {
                case 0: newGame(); break;              // PLAY
                case 1: showControls_ = true; break;   // CONTROLS
                default: running_ = false; break;      // QUIT
            }
            break;
        case InputAction::Quit: running_ = false; break;
        default: break; // a inclinacao nao faz nada nos menus
    }
}

void Game::handlePauseInput(InputAction a) {
    switch (a) {
        case InputAction::ButtonA: pauseMenu_.move(1); break;
        case InputAction::ButtonB:
            switch (pauseMenu_.selected()) {
                case 0: state_ = stateBeforePause_; break; // RESUME
                case 1: newGame(); break;                  // RESTART
                case 2: openMenu(); break;                 // MAIN MENU
                default: running_ = false; break;          // QUIT
            }
            break;
        case InputAction::Quit: running_ = false; break;
        default: break;
    }
}

void Game::newGame() {
    score_ = 0;
    lives_ = 2;
    level_ = 1;
    startLevel();
}

void Game::pickMaze() {
    const int n = static_cast<int>(mazes_.size());
    int idx = std::uniform_int_distribution<int>(0, n - 1)(rng_);
    if (n > 1 && idx == currentMaze_) // nao repete o mapa anterior
        idx = (idx + 1 + std::uniform_int_distribution<int>(0, n - 2)(rng_)) % n;
    currentMaze_ = idx;
    maze_ = mazes_[idx]; // copia limpa: pontos intactos
}

void Game::buildEntities() {
    const Maze::Cell start = maze_.playerStart();
    player_ = std::make_unique<Player>(start.x, start.y);

    // fantasmas: o primeiro nasce na saida 'X' (ja perseguindo); os outros na casa ('1', '2', '3')
    const Maze::Cell s0 = maze_.ghostSpawn(0), s1 = maze_.ghostSpawn(1);
    const Maze::Cell s2 = maze_.ghostSpawn(2), s3 = maze_.ghostSpawn(3);
    // quanto maior a fase, mais cedo os fantasmas saem da casa
    auto release = [&](int base) { return std::max(1, static_cast<int>(static_cast<float>(base) * diff_.releaseScale)); };
    ghosts_.clear();
    ghosts_.push_back(std::make_unique<ChaserGhost>(s0.x, s0.y, 0, true));
    ghosts_.push_back(std::make_unique<AmbushGhost>(s1.x, s1.y, release(8), false));
    ghosts_.push_back(std::make_unique<FlankGhost>(s2.x, s2.y, release(30), false));
    ghosts_.push_back(std::make_unique<ShyGhost>(s3.x, s3.y, release(60), false));

    entities_.clear();
    entities_.push_back(player_.get());
    for (auto& g : ghosts_) entities_.push_back(g.get());
}

void Game::startLevel() {
    diff_ = Difficulty::forLevel(level_); // dificuldade da fase
    pickMaze();
    buildEntities();
    resetEntities();
}

void Game::resetEntities() {
    for (Entity* e : entities_) e->reset();
    frightTimer_ = 0;
    combo_ = 0;
    scatter_ = true;
    modeTimer_ = diff_.scatterTicks;
    ghostAcc_ = 0.0f;
    state_ = GamePhase::Ready;
    timer_ = 16;
}

void Game::handleInput(InputAction a) {
    if (a == InputAction::Quit) { running_ = false; return; }
    if (state_ == GamePhase::Menu) { handleMenuInput(a); return; }
    if (state_ == GamePhase::Paused) { handlePauseInput(a); return; }

    switch (a) {
        // inclinacao do acelerometro = direcao desejada
        case InputAction::Up: player_->setDesiredDirection(0, -1); break;
        case InputAction::Down: player_->setDesiredDirection(0, 1); break;
        case InputAction::Left: player_->setDesiredDirection(-1, 0); break;
        case InputAction::Right: player_->setDesiredDirection(1, 0); break;
        // botao A: pausa durante a partida (e menu principal no fim de jogo)
        case InputAction::ButtonA:
            if (state_ == GamePhase::Playing || state_ == GamePhase::Ready) openPause();
            else if (state_ == GamePhase::GameOver) openMenu();
            break;
        // botao B: nova partida no fim de jogo
        case InputAction::ButtonB:
            if (state_ == GamePhase::GameOver) newGame();
            break;
        case InputAction::Quit: break;
    }
}

void Game::addScore(int pts) {
    score_ += pts;
    high_ = std::max(high_, score_);
}

void Game::powerUp() {
    frightTimer_ = diff_.frightTicks;
    combo_ = 0;
    for (auto& g : ghosts_) g->frighten();
}

void Game::checkCollisions() {
    const Entity& p = *player_;
    for (auto& g : ghosts_) {
        if (!g->collidable()) continue;
        const bool same = g->x() == p.x() && g->y() == p.y();
        const bool swapped = g->x() == p.prevX() && g->y() == p.prevY() &&
                             g->prevX() == p.x() && g->prevY() == p.y();
        if (!same && !swapped) continue;

        if (g->frightened()) {
            ++combo_;
            addScore(100 << std::min(combo_, 4)); // 200, 400, 800, 1600
            g->eat();
        } else {
            state_ = GamePhase::Dying;
            timer_ = kDeathTicks;
            return;
        }
    }
}

void Game::update() {
    switch (state_) {
        case GamePhase::Menu:
            ++menuTick_;
            return;
        case GamePhase::Paused:
        case GamePhase::GameOver: return;
        case GamePhase::Ready:
            if (--timer_ <= 0) state_ = GamePhase::Playing;
            return;
        case GamePhase::Dying:
            if (--timer_ <= 0) {
                if (lives_ <= 0) {
                    state_ = GamePhase::GameOver;
                } else {
                    --lives_;
                    resetEntities();
                }
            }
            return;
        case GamePhase::Won:
            if (--timer_ <= 0) {
                ++level_;
                startLevel();
            }
            return;
        case GamePhase::Playing: break;
    }

    ++tick_;
    World world{maze_, *player_, ghosts_[0].get(), scatter_, tick_};

    player_->update(world);
    switch (player_->takeEaten()) {
        case '.': addScore(10); break;
        case 'o': addScore(50); powerUp(); break;
        default: break;
    }
    checkCollisions();
    if (state_ != GamePhase::Playing) return;

    // alterna dispersao/perseguicao (pausado enquanto ha fantasmas assustados)
    if (frightTimer_ > 0) {
        if (--frightTimer_ == 0)
            for (auto& g : ghosts_) g->clearFright();
    } else if (--modeTimer_ <= 0) {
        scatter_ = !scatter_;
        world.scatter = scatter_;
        modeTimer_ = scatter_ ? diff_.scatterTicks : diff_.chaseTicks;
        for (auto& g : ghosts_) g->reverse();
    }

    // velocidade dos fantasmas relativa ao jogador: acumula a fracao e so anda quando completa 1 passo
    ghostAcc_ += diff_.ghostSpeed;
    if (ghostAcc_ >= 1.0f) {
        ghostAcc_ -= 1.0f;
        for (auto& g : ghosts_) g->update(world);
    } else {
        for (auto& g : ghosts_) g->hold();
    }
    checkCollisions();

    if (state_ == GamePhase::Playing && maze_.dotsLeft() <= 0) {
        state_ = GamePhase::Won;
        timer_ = 20;
    }
}

void Game::render(GraphicsManager& gfx, float alpha) const {
    if (state_ == GamePhase::Menu) {
        MenuInfo info;
        info.items = menu_.items();
        info.selected = menu_.selected();
        info.controlsPage = showControls_;
        info.highScore = high_;
        info.width = static_cast<float>(windowWidth());
        info.height = static_cast<float>(windowHeight());
        gfx.beginFrame(kBlack);
        gfx.drawMenu(info, menuTick_);
        gfx.endFrame();
        return;
    }

    const float cell = static_cast<float>(CELL);
    const float winW = static_cast<float>(windowWidth()), winH = static_cast<float>(windowHeight());
    // centraliza o labirinto na area livre entre o HUD de cima e o de baixo
    const float ox = (winW - static_cast<float>(maze_.width()) * cell) / 2.0f;
    const float oy = HUD_TOP + (winH - HUD_TOP - HUD_BOTTOM - static_cast<float>(maze_.height()) * cell) / 2.0f;

    FrameInfo frame;
    frame.phase = state_;
    frame.alpha = alpha;
    frame.tick = tick_;
    frame.cell = cell;
    frame.originX = ox;
    frame.originY = oy;
    frame.frightTimer = frightTimer_;
    frame.deathProgress = (state_ == GamePhase::Dying) ? static_cast<float>(kDeathTicks - timer_) / kDeathTicks : 0.0f;

    HudInfo hud;
    hud.score = score_;
    hud.high = high_;
    hud.level = level_;
    hud.lives = lives_;
    hud.width = winW;
    hud.livesY = winH - HUD_BOTTOM / 2.0f;
    hud.messageY = oy + static_cast<float>(maze_.ghostHome().y + 3) * cell + 2;
    hud.message = state_ == GamePhase::Ready ? HudMessage::Ready
                : state_ == GamePhase::GameOver ? HudMessage::GameOver
                : HudMessage::None;

    std::vector<const IDrawable*> drawables(entities_.begin(), entities_.end());

    const bool flash = (state_ == GamePhase::Won && (timer_ / 3) % 2 == 0);
    const bool pellets = (state_ != GamePhase::Playing) || (tick_ / 4) % 2 == 0;

    gfx.beginFrame(kBlack);
    gfx.drawMaze(maze_, frame, flash, pellets);
    gfx.drawEntities(drawables, frame);
    gfx.drawHud(hud);

    if (state_ == GamePhase::Paused) {
        MenuInfo pause;
        pause.items = pauseMenu_.items();
        pause.selected = pauseMenu_.selected();
        pause.width = static_cast<float>(windowWidth());
        pause.height = static_cast<float>(windowHeight());
        gfx.drawPauseMenu(pause);
    }
    gfx.endFrame();
}

} // namespace pac
