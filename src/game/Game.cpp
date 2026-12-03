#include "game/Game.hpp"

#include <algorithm>
#include <cmath>

namespace pac {

namespace {

constexpr int kDeathTicks = 24; // duracao da animacao de morte (em passos de UI)

} // namespace

// Inicia um jogo novo, abre o menu e cria as 5 threads de personagem (via EntityManager).
Game::Game(std::vector<Maze> mazes, const DesiredDirection* direction, IThreadAdapter& threads,
           IRandomAdapter& random)
    : threads_(threads), level_(std::move(mazes), threads, random),
      entities_(*this, threads, random, direction, level_.maze()) {
    newGame();
    screen_.openMenu();
    entities_.start(threads_); // so agora: tudo construido e configurado
}

// Sinaliza o shutdown e destroi (junta) as tarefas antes dos demais membros.
Game::~Game() {
    shutdown_ = true;
    entities_.join(); // as tarefas usam membros do Game: juntar antes de destruir
}

int Game::windowWidth() const { return level_.windowWidth(); }

int Game::windowHeight() const { return level_.windowHeight(); }

// Duracao do passo logico da dificuldade atual.
std::uint32_t Game::tickMs() const { return level_.tickMs(); }

// Reseta pontuacao/vidas/fase e inicia a primeira fase (o recorde e mantido).
void Game::newGame() {
    score_ = 0;
    lives_ = 2;
    startLevel(1);
}

// Inicia a fase `number` (dificuldade + mapa sorteado) e reposiciona as entidades.
void Game::startLevel(int number) {
    level_.start(number);
    entities_.configure(level_);
    resetEntities();
}

// Reposiciona todas as entidades no mapa, zera medo/combo, volta ao modo dispersao e entra em Ready.
void Game::resetEntities() {
    entities_.reset(level_.maze());
    frightTimer_ = 0;
    combo_ = 0;
    scatter_ = true;
    modeTimer_ = level_.difficulty().scatterTicks;
    screen_.set(GamePhase::Ready);
    screen_.setTimer(16);
}

// Entrada da thread de UI: menus tem tratamento proprio; em jogo, A pausa (ou volta ao menu no
// fim de jogo) e B reinicia no fim de jogo. A inclinacao e lida direto pelo jogador.
void Game::handleInput(InputAction a) {
    std::lock_guard<IMutex> lk(*rules_);
    screen_.applyPendingPause();
    if (a == InputAction::Quit) { running_ = false; return; }
    if (screen_.is(GamePhase::Menu)) { apply(screen_.handleMenuInput(a)); return; }
    if (screen_.is(GamePhase::Paused)) { apply(screen_.handlePauseInput(a)); return; }

    switch (a) {
        // inclinacao do acelerometro = direcao desejada
        // a inclinacao nao passa pelo Game: o jogador le a direcao direto (DesiredDirection)
        case InputAction::Up:
        case InputAction::Down:
        case InputAction::Left:
        case InputAction::Right: break;
        // botao A: pausa durante a partida (e menu principal no fim de jogo)
        case InputAction::ButtonA:
            if (screen_.is(GamePhase::Playing) || screen_.is(GamePhase::Ready)) screen_.openPause();
            else if (screen_.is(GamePhase::GameOver)) screen_.openMenu();
            break;
        // botao B: nova partida no fim de jogo
        case InputAction::ButtonB:
            if (screen_.is(GamePhase::GameOver)) newGame();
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
    frightTimer_ = level_.difficulty().frightTicks;
    combo_ = 0;
    entities_.frighten();
}

// Fantasma assustado e comido (200, 400, 800, 1600 em combo); caso contrario o jogador morre (Playing -> Dying).
void Game::checkCollisions() {
    int eaten = 0;
    const bool playerHit = entities_.checkCollisions(eaten);
    for (int i = 0; i < eaten; ++i) {
        ++combo_;
        addScore(100 << std::min(combo_, 4)); // 200, 400, 800, 1600
    }
    if (playerHit && screen_.goTo(GamePhase::Playing, GamePhase::Dying)) {
        screen_.setTimer(kDeathTicks);
        wakeUi(); // saiu do estado "rodando": a thread de UI volta a gerenciar a tela
    }
}

// Thread de UI: gerencia as telas (menu, pausa, pronto, morte, vitoria, fim de jogo). Com o jogo
// rodando (Playing) nao faz nada: quem anda e quem aplica as regras sao as tarefas das entidades.
void Game::update() {
    std::lock_guard<IMutex> lk(*rules_);
    screen_.applyPendingPause();
    switch (screen_.phase()) {
        case GamePhase::Menu:
            screen_.tickMenu();
            return;
        case GamePhase::Paused:
        case GamePhase::GameOver:
        case GamePhase::Playing: return;
        case GamePhase::Ready:
            if (screen_.tickTimer()) screen_.goTo(GamePhase::Ready, GamePhase::Playing);
            return;
        case GamePhase::Dying:
            if (screen_.tickTimer()) {
                if (lives_ <= 0) {
                    screen_.set(GamePhase::GameOver);
                } else {
                    --lives_;
                    resetEntities();
                }
            }
            return;
        case GamePhase::Won:
            if (screen_.tickTimer()) startLevel(level_.number() + 1);
            return;
    }
}

// ISR dos botoes: pausa se Playing/Ready e acorda a UI; retorna true se pausou.
bool Game::pauseIfRunning() { // contexto de ISR
    if (!screen_.pauseIfRunning()) return false;
    wakeUi(); // a thread de UI acorda para desenhar a tela de pausa
    return true;
}

// Executa o que a tela pediu ao Game.
void Game::apply(ScreenAction a) {
    switch (a) {
        case ScreenAction::NewGame: newGame(); break;
        case ScreenAction::Quit: running_ = false; break;
        case ScreenAction::None: break;
    }
}

// Thread do jogo: coleta o que a tela precisa (copia do mapa + estado visual de cada entidade), publica o
// estado e posta o quadro completo na fila consumida pela thread grafica.
void Game::commit() {
    std::lock_guard<IMutex> lk(*rules_);
    screen_.applyPendingPause();
    auto s = buildState();
    if (!s->menu) {
        s->map = level_.maze().snapshot();
        s->entities = entities_.drawInfos();
    }
    shared_.write(s);
    frames_.push(std::move(s));
}

// Tarefas das entidades: so atualizam o estado compartilhado (o quadro e postado pela thread do jogo).
void Game::commitLocked() {
    screen_.applyPendingPause();
    shared_.write(buildState());
}

// Monta a instantanea: no menu, so os dados do menu; na partida, quadro, HUD, posicoes, efeitos
// (flash/pastilhas piscando) e menu de pausa. O labirinto e centralizado entre os HUDs.
std::shared_ptr<GameState> Game::buildState() const {
    auto snap = std::make_shared<GameState>();
    const GamePhase ph = screen_.phase();

    if (ph == GamePhase::Menu) {
        snap->menu = true;
        const Menu menu = screen_.menu(); // copia consistente (itens + selecao)
        snap->menuInfo.items = menu.items();
        snap->menuInfo.selected = menu.selected();
        snap->menuInfo.controlsPage = screen_.showControls();
        snap->menuInfo.highScore = high_;
        snap->menuInfo.width = static_cast<float>(windowWidth());
        snap->menuInfo.height = static_cast<float>(windowHeight());
        snap->menuTick = screen_.menuTick();
        return snap;
    }

    const float cell = static_cast<float>(CELL);
    const float winW = static_cast<float>(windowWidth()), winH = static_cast<float>(windowHeight());
    // centraliza o labirinto na area livre entre o HUD de cima e o de baixo
    const float ox = (winW - static_cast<float>(level_.maze().width()) * cell) / 2.0f;
    const float oy = HUD_TOP + (winH - HUD_TOP - HUD_BOTTOM - static_cast<float>(level_.maze().height()) * cell) / 2.0f;

    FrameInfo& frame = snap->frame;
    frame.phase = ph;
    frame.tick = tick_;
    frame.cell = cell;
    frame.originX = ox;
    frame.originY = oy;
    frame.frightTimer = frightTimer_;
    frame.deathProgress = (ph == GamePhase::Dying) ? static_cast<float>(kDeathTicks - screen_.timer()) / kDeathTicks : 0.0f;

    HudInfo& hud = snap->hud;
    hud.score = score_;
    hud.high = high_;
    hud.level = level_.number();
    hud.lives = lives_;
    hud.width = winW;
    hud.livesY = winH - HUD_BOTTOM / 2.0f;
    hud.messageY = oy + static_cast<float>(level_.maze().ghostHome().y + 3) * cell + 2;
    hud.message = ph == GamePhase::Ready ? HudMessage::Ready
                : ph == GamePhase::GameOver ? HudMessage::GameOver
                : HudMessage::None;

    snap->tick = tick_;
    snap->scatter = scatter_;
    snap->player = entities_.playerPos();
    snap->chaser = entities_.chaserPos();

    snap->flash = (ph == GamePhase::Won && (screen_.timer() / 3) % 2 == 0);
    snap->pellets = (ph != GamePhase::Playing) || (tick_ / 4) % 2 == 0;

    if (ph == GamePhase::Paused) {
        snap->paused = true;
        const Menu pause = screen_.pauseMenu();
        snap->pauseInfo.items = pause.items();
        snap->pauseInfo.selected = pause.selected();
        snap->pauseInfo.width = winW;
        snap->pauseInfo.height = winH;
    }
    return snap;
}

} // namespace pac
