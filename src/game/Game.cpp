#include "game/Game.hpp"

#include <algorithm>
#include <cmath>

namespace pac {

namespace {

constexpr int kDeathTicks = 24; // duracao da animacao de morte (em passos de UI)

} // namespace

// Inicia um jogo novo, abre o menu e cria as 5 threads de personagem (uma classe por personagem).
Game::Game(std::vector<Maze> mazes, const DesiredDirection* direction, IThreadAdapter& threads,
           IRandomAdapter& random)
    : threads_(threads), random_(random), mazes_(std::move(mazes)), direction_(direction) {
    // um personagem por classe (entidade + thread), na ordem dos indices; as tarefas ficam ociosas ate o jogo rodar
    auto player = std::make_unique<PlayerThread>(*this, direction_);
    player_ = player.get();
    entityThreads_.push_back(std::move(player));
    ghosts_.push_back(addGhost<ChaserThread>());
    ghosts_.push_back(addGhost<AmbushThread>());
    ghosts_.push_back(addGhost<FlankThread>());
    ghosts_.push_back(addGhost<ShyThread>());
    for (std::size_t i = 0; i < entityThreads_.size(); ++i) {
        entityThreads_[i]->bindMaze(maze_);      // todos compartilham o mesmo mapa
        entityThreads_[i]->bindView(*views_[i]); // cada um escreve so no proprio estado visual
    }

    newGame();
    openMenu();
    for (auto& t : entityThreads_) t->start(threads_); // so agora: tudo construido e configurado
}

// Um estado compartilhado por entidade (kEntities).
std::vector<std::unique_ptr<SharedEntityState>> Game::makeViews(IThreadAdapter& threads) {
    std::vector<std::unique_ptr<SharedEntityState>> v;
    for (std::size_t i = 0; i < kEntities; ++i) v.push_back(std::make_unique<SharedEntityState>(threads));
    return v;
}

// Sinaliza o shutdown e destroi (junta) as tarefas antes dos demais membros.
Game::~Game() {
    shutdown_ = true;
    for (auto& t : entityThreads_) t->join(); // as tarefas usam membros das derivadas: juntar antes de destruir
    entityThreads_.clear();
}

// A janela cabe no maior mapa da biblioteca; os menores ficam centralizados.
int Game::windowWidth() const {
    int w = MIN_WINDOW_W;
    for (const Maze& m : mazes_) w = std::max(w, m.width() * CELL);
    return w;
}

// Altura = maior mapa + HUDs (minimo MIN_WINDOW_H).
int Game::windowHeight() const {
    int h = MIN_WINDOW_H;
    for (const Maze& m : mazes_) h = std::max(h, m.height() * CELL + HUD_TOP + HUD_BOTTOM);
    return h;
}

// Duracao do passo logico da dificuldade atual.
std::uint32_t Game::tickMs() const {
    return static_cast<std::uint32_t>(diff_.tickMs);
}

// Reinicia o menu principal e muda o estado para Menu.
void Game::openMenu() {
    menu_.reset();
    showControls_ = false;
    state_ = GamePhase::Menu;
}

// Reinicia o menu de pausa, guarda Ready/Playing e muda para Paused.
void Game::openPause() {
    pauseMenu_.reset();
    stateBeforePause_ = state_.load(); // Ready ou Playing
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

// Pausa: A avanca a selecao; B executa RESUME, RESTART, MAIN MENU ou QUIT.
void Game::handlePauseInput(InputAction a) {
    switch (a) {
        case InputAction::ButtonA: pauseMenu_.move(1); break;
        case InputAction::ButtonB:
            switch (pauseMenu_.selected()) {
                case 0: state_ = stateBeforePause_.load(); break; // RESUME
                case 1: newGame(); break;                  // RESTART
                case 2: openMenu(); break;                 // MAIN MENU
                default: running_ = false; break;          // QUIT
            }
            break;
        case InputAction::Quit: running_ = false; break;
        default: break;
    }
}

// Reseta pontuacao/vidas/fase e inicia a primeira fase (o recorde e mantido).
void Game::newGame() {
    score_ = 0;
    lives_ = 2;
    level_ = 1;
    startLevel();
}

// Sorteia um mapa da biblioteca (diferente do anterior, se houver mais de um) e o instala.
void Game::pickMaze() {
    const int n = static_cast<int>(mazes_.size());
    int idx = rng_->range(0, n - 1);
    if (n > 1 && idx == currentMaze_) // nao repete o mapa anterior
        idx = (idx + 1 + rng_->range(0, n - 2)) % n;
    currentMaze_ = idx;
    maze_.load(mazes_[idx]); // copia limpa: pontos intactos
}

// Configura jogador e fantasmas com as posicoes do mapa atual (os personagens sao os mesmos a cada fase).
// Lambda release: converte a % base de liberacao pela releaseScale da dificuldade.
void Game::buildEntities() {
    const Maze::Cell start = maze_.playerStart();
    player_->configure(start.x, start.y);

    // fantasmas: o primeiro nasce na saida 'X' (ja perseguindo); os outros na casa ('1', '2', '3')
    const Maze::Cell s0 = maze_.ghostSpawn(0), s1 = maze_.ghostSpawn(1);
    const Maze::Cell s2 = maze_.ghostSpawn(2), s3 = maze_.ghostSpawn(3);
    // cada fantasma sai da casa quando o jogador ja comeu essa % dos pontos da fase; quanto maior a fase,
    // menor a porcentagem (releaseScale diminui), entao saem mais cedo
    auto release = [&](float basePct) { return basePct * diff_.releaseScale; };
    ghosts_[0]->configure(s0.x, s0.y, 0.0f, true); // nasce fora da casa
    ghosts_[1]->configure(s1.x, s1.y, release(10.0f), false);
    ghosts_[2]->configure(s2.x, s2.y, release(30.0f), false);
    ghosts_[3]->configure(s3.x, s3.y, release(50.0f), false);
}

// Periodo base (jogador ou fantasma) dividido pelo fator de velocidade da entidade.
float Game::periodOf(std::size_t i) const {
    const float base = (i == 0) ? diff_.playerPeriodMs() : diff_.ghostPeriodMs();
    return base / entityThreads_[i]->speedFactor();
}

// Aplica a dificuldade da fase, sorteia o mapa e recria/reposiciona as entidades.
void Game::startLevel() {
    diff_ = Difficulty::forLevel(level_); // dificuldade da fase
    pickMaze();
    buildEntities();
    resetEntities();
}

// Reposiciona todas as entidades no mapa, zera medo/combo, volta ao modo dispersao e entra em Ready.
void Game::resetEntities() {
    maze_.clearEntities();
    for (std::size_t i = 0; i < entityThreads_.size(); ++i) {
        entityThreads_[i]->reset();
        maze_.place(static_cast<int>(i), entityThreads_[i]->x(), entityThreads_[i]->y()); // posicao inicial no mapa
    }
    frightTimer_ = 0;
    combo_ = 0;
    scatter_ = true;
    modeTimer_ = diff_.scatterTicks;
    state_ = GamePhase::Ready;
    timer_ = 16;
}

// Entrada da thread de UI: menus tem tratamento proprio; em jogo, A pausa (ou volta ao menu no
// fim de jogo) e B reinicia no fim de jogo. A inclinacao e lida direto pelo jogador.
void Game::handleInput(InputAction a) {
    std::lock_guard<IMutex> lk(*rules_);
    applyPendingPause();
    if (a == InputAction::Quit) { running_ = false; return; }
    if (state_ == GamePhase::Menu) { handleMenuInput(a); return; }
    if (state_ == GamePhase::Paused) { handlePauseInput(a); return; }

    switch (a) {
        // inclinacao do acelerometro = direcao desejada
        // a inclinacao nao passa pelo Game: o jogador le a direcao direto (DesiredDirection)
        case InputAction::Up:
        case InputAction::Down:
        case InputAction::Left:
        case InputAction::Right: break;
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

// Soma pontos e atualiza o recorde.
void Game::addScore(int pts) {
    score_ += pts;
    high_ = std::max(high_, score_);
}

// Inicia o tempo de medo e assusta todos os fantasmas.
void Game::powerUp() {
    frightTimer_ = diff_.frightTicks;
    combo_ = 0;
    for (auto& g : ghosts_) g->frighten();
}

// Colisao = mesma celula ou troca de posicao no mesmo passo. Fantasma assustado e comido (200, 400, 800,
// 1600 em combo); caso contrario o jogador morre (Playing -> Dying).
void Game::checkCollisions() {
    const EntityThread& p = *player_;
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
            if (goTo(GamePhase::Playing, GamePhase::Dying)) {
                timer_ = kDeathTicks;
                wakeUi(); // saiu do estado "rodando": a thread de UI volta a gerenciar a tela
            }
            return;
        }
    }
}

// Thread de UI: gerencia as telas (menu, pausa, pronto, morte, vitoria, fim de jogo). Com o jogo
// rodando (Playing) nao faz nada: quem anda e quem aplica as regras sao as tarefas das entidades.
void Game::update() {
    std::lock_guard<IMutex> lk(*rules_);
    applyPendingPause();
    switch (state_.load()) {
        case GamePhase::Menu:
            ++menuTick_;
            return;
        case GamePhase::Paused:
        case GamePhase::GameOver:
        case GamePhase::Playing: return;
        case GamePhase::Ready:
            if (--timer_ <= 0) goTo(GamePhase::Ready, GamePhase::Playing);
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
    }
}

// ISR dos botoes: pausa de forma atomica se Playing/Ready; retorna true se pausou.
bool Game::pauseIfRunning() { // contexto de ISR
    GamePhase p = state_.load();
    if (p != GamePhase::Playing && p != GamePhase::Ready) return false; // nao esta rodando
    stateBeforePause_ = p;
    pauseMenuStale_ = true;
    if (!state_.compare_exchange_strong(p, GamePhase::Paused)) return false; // o estado mudou no meio: nao pausou
    wakeUi(); // a thread de UI acorda para desenhar a tela de pausa
    return true;
}

// Se a ISR pausou, zera o menu de pausa (feito na thread do jogo, nao na ISR).
void Game::applyPendingPause() {
    if (pauseMenuStale_.exchange(false)) pauseMenu_.reset();
}

// Transicao atomica (compare-exchange): so ocorre se o estado ainda for `from`.
bool Game::goTo(GamePhase from, GamePhase to) {
    return state_.compare_exchange_strong(from, to);
}

// Thread do jogo: coleta o que a tela precisa (copia do mapa + estado visual de cada entidade), publica o
// estado e posta o quadro completo na fila consumida pela thread grafica.
void Game::commit() {
    std::lock_guard<IMutex> lk(*rules_);
    applyPendingPause();
    auto s = buildState();
    if (!s->menu) {
        s->map = maze_.snapshot();
        for (const auto& v : views_) s->entities.push_back(v->drawInfo());
    }
    shared_.write(s);
    frames_.push(std::move(s));
}

// Tarefas das entidades: so atualizam o estado compartilhado (o quadro e postado pela thread do jogo).
void Game::commitLocked() {
    applyPendingPause();
    shared_.write(buildState());
}

// Monta a instantanea: no menu, so os dados do menu; na partida, quadro, HUD, posicoes, efeitos
// (flash/pastilhas piscando) e menu de pausa. O labirinto e centralizado entre os HUDs.
std::shared_ptr<GameState> Game::buildState() const {
    auto snap = std::make_shared<GameState>();

    if (state_ == GamePhase::Menu) {
        snap->menu = true;
        snap->menuInfo.items = menu_.items();
        snap->menuInfo.selected = menu_.selected();
        snap->menuInfo.controlsPage = showControls_;
        snap->menuInfo.highScore = high_;
        snap->menuInfo.width = static_cast<float>(windowWidth());
        snap->menuInfo.height = static_cast<float>(windowHeight());
        snap->menuTick = menuTick_;
        return snap;
    }

    const float cell = static_cast<float>(CELL);
    const float winW = static_cast<float>(windowWidth()), winH = static_cast<float>(windowHeight());
    // centraliza o labirinto na area livre entre o HUD de cima e o de baixo
    const float ox = (winW - static_cast<float>(maze_.width()) * cell) / 2.0f;
    const float oy = HUD_TOP + (winH - HUD_TOP - HUD_BOTTOM - static_cast<float>(maze_.height()) * cell) / 2.0f;

    FrameInfo& frame = snap->frame;
    frame.phase = state_;
    frame.tick = tick_;
    frame.cell = cell;
    frame.originX = ox;
    frame.originY = oy;
    frame.frightTimer = frightTimer_;
    frame.deathProgress = (state_ == GamePhase::Dying) ? static_cast<float>(kDeathTicks - timer_) / kDeathTicks : 0.0f;

    HudInfo& hud = snap->hud;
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

    snap->tick = tick_;
    snap->scatter = scatter_;
    snap->player = player_->pos();
    snap->chaser = ghosts_[0]->pos();

    snap->flash = (state_ == GamePhase::Won && (timer_ / 3) % 2 == 0);
    snap->pellets = (state_ != GamePhase::Playing) || (tick_ / 4) % 2 == 0;

    if (state_ == GamePhase::Paused) {
        snap->paused = true;
        snap->pauseInfo.items = pauseMenu_.items();
        snap->pauseInfo.selected = pauseMenu_.selected();
        snap->pauseInfo.width = winW;
        snap->pauseInfo.height = winH;
    }
    return snap;
}

} // namespace pac
