// Composition root: unico lugar que sabe quais adapters concretos estao em uso
// e de onde vem os mapas.
//
// Uso: chomper [pasta_ou_arquivos_de_mapa...]
//   sem argumentos: carrega todos os maps/*.txt; a cada fase um deles e sorteado.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "adapters/SDL2GraphicsAdapter.hpp"
#include "adapters/SDL2InputAdapter.hpp"
#include "adapters/SimInterruptAdapter.hpp"
#include "adapters/SimThreadAdapter.hpp"
#include "game/Game.hpp"
#include "game/Maze.hpp"
#include "graphics/GraphicsManager.hpp"
#include "input/InputManager.hpp"
#include "threading/ActionQueue.hpp"
#include "threading/Priorities.hpp"

namespace fs = std::filesystem;

namespace {

// Todos os .txt de uma pasta, em ordem alfabetica.
void addDirectory(const fs::path& dir, std::vector<std::string>& out) {
    std::vector<std::string> found;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.is_regular_file() && e.path().extension() == ".txt") found.push_back(e.path().string());
    std::sort(found.begin(), found.end());
    out.insert(out.end(), found.begin(), found.end());
}

// Lista de arquivos de mapa a partir dos argumentos ou da pasta padrao.
std::vector<std::string> collectMapPaths(int argc, char** argv) {
    std::vector<std::string> paths;
    if (argc > 1) {
        for (int i = 1; i < argc; ++i) {
            if (fs::is_directory(argv[i])) addDirectory(argv[i], paths);
            else paths.push_back(argv[i]);
        }
        return paths;
    }
    // padrao: pasta maps ao lado do executavel ou na raiz do projeto
    for (const char* cand : {"maps", "../maps", "../../maps"}) {
        if (fs::is_directory(cand)) {
            addDirectory(cand, paths);
            break;
        }
    }
    return paths;
}

} // namespace

int main(int argc, char** argv) {
    std::srand(static_cast<unsigned>(std::time(nullptr))); // aleatoriedade dos fantasmas assustados

    std::vector<pac::Maze> mazes;
    for (const std::string& path : collectMapPaths(argc, argv)) {
        pac::Maze maze;
        std::string error;
        if (maze.loadFromFile(path, error)) {
            mazes.push_back(std::move(maze));
            std::printf("mapa carregado: %s\n", path.c_str());
        } else {
            std::fprintf(stderr, "Aviso - mapa ignorado: %s\n", error.c_str());
        }
    }
    if (mazes.empty()) {
        std::fprintf(stderr, "Erro: nenhum mapa valido encontrado (pasta maps/ ou argumentos).\n");
        return 1;
    }

    pac::SimThreadAdapter threads; // trocar por FreeRTOSThreadAdapter ao portar para a Black Pill
    pac::SimInterruptAdapter irq(threads); // trocar pelo adapter de EXTI da Black Pill
    pac::ActionQueue actions(irq); // ISRs de entrada -> thread de UI (botoes) e -> Player (direcao)
    pac::Game game(std::move(mazes), &actions.direction(), threads); // o Player le a inclinacao direto, sem passar pelo Game
    const int winW = game.windowWidth(), winH = game.windowHeight();

    // Threads do sistema. TODAS sao tarefas do escalonador do IThreadAdapter (thread Kernel na simulacao),
    // que decide quando cada uma roda (periodo e prioridade):
    //   Game (UI) - menus, pausa, pronto, morte, vitoria, fim de jogo; DORME enquanto o jogo esta rodando
    //   Player e 4 fantasmas - criados pelo Game; cada um anda no proprio periodo e aplica as regras
    //   Graphics  - dona da janela SDL; coleta sozinha o mapa (game.map()) e os quadros (game.frames())
    // A entrada NAO e thread de software: botoes/acelerometro sao INTERRUPCOES (IInterruptAdapter).

    // --- thread grafica (SDL exige criar e usar a janela sempre na mesma thread: tudo no 1o ciclo) ---
    auto gfxReady = threads.createSemaphore();
    bool gfxOk = false;
    std::unique_ptr<pac::GraphicsManager> gfx;
    auto graphicsThread = threads.createPeriodicThread({"Graphics", pac::prio::Graphics}, [&]() -> std::uint32_t {
        if (!gfx) { // 1o ciclo: cria a janela
            gfx = std::make_unique<pac::GraphicsManager>(std::make_unique<pac::SDL2GraphicsAdapter>());
            if (!gfx->init("Maze Chomper", winW, winH)) {
                std::fprintf(stderr, "Falha ao iniciar o sistema grafico.\n");
                gfx.reset();
                gfxReady->give();
                return 0;
            }
            if (!gfx->loadSprites()) std::fprintf(stderr, "Aviso: alguns sprites nao foram carregados.\n");
            gfx->attachFrames(&game.frames());
            gfx->attachMap(&game.map()); // o proprio gerenciador coleta o estado do mapa
            gfx->attachEntities(game.entityViews()); // e o de cada entidade (so ela escreve no seu)
            gfxOk = true;
            gfxReady->give();
            return 1;
        }
        if (!game.isRunning()) {
            gfx->shutdown();
            gfx.reset();
            return 0;
        }
        gfx->pumpEvents();
        gfx->render();
        return 1;
    });

    gfxReady->take();
    if (!gfxOk) {
        graphicsThread->join();
        return 1;
    }

    // acelerometro + 2 botoes (aqui simulados pelo teclado)
    pac::InputManager input(std::make_unique<pac::SDL2InputAdapter>());
    if (!input.init()) {
        std::fprintf(stderr, "Falha ao iniciar a entrada.\n");
        game.requestQuit();
        graphicsThread->join();
        return 1;
    }

    // --- rotinas de interrupcao (curtas, sem bloquear) ---
    // Botao: se o jogo esta rodando, a propria ISR muda o estado para PAUSA (e acorda a UI);
    // senao, enfileira a acao e acorda a UI para trata-la.
    auto onButton = [&](pac::InputAction a) {
        if (game.pauseIfRunning()) return;
        actions.push({a});
        game.wakeUi();
    };
    std::atomic<int> sensorDir{static_cast<int>(pac::InputAction::Left)}; // "registrador" do acelerometro
    irq.attach(pac::Irq::ButtonA, pac::irqprio::Button, [&] { onButton(pac::InputAction::ButtonA); });
    irq.attach(pac::Irq::ButtonB, pac::irqprio::Button, [&] { onButton(pac::InputAction::ButtonB); });
    irq.attach(pac::Irq::Quit, pac::irqprio::Quit, [&] {
        actions.push({pac::InputAction::Quit});
        game.wakeUi(); // a UI pode estar dormindo (jogo rodando)
    });
    irq.attach(pac::Irq::Accel, pac::irqprio::Accel,
               [&] { actions.push({static_cast<pac::InputAction>(sensorDir.load())}); }); // le o sensor
    irq.enable(pac::Irq::ButtonA);
    irq.enable(pac::Irq::ButtonB);
    irq.enable(pac::Irq::Quit);
    irq.enable(pac::Irq::Accel);

    // Botoes: interrupcao no INSTANTE da pressao (EXTI). O adapter de entrada chama este callback no contexto
    // do "hardware"; ele so aciona a linha, e o despachante roda a ISR acima.
    input.onButton([&](pac::Button b) { irq.raise(b == pac::Button::A ? pac::Irq::ButtonA : pac::Irq::ButtonB); });

    // --- "hardware" simulado: varre so o que nao tem interrupcao propria (inclinacao e fechar a janela) ---
    auto hardwareSim = threads.createThread({"HwSim", 0}, [&] {
        while (game.isRunning()) {
            for (pac::InputAction a : input.poll()) {
                switch (a) {
                    case pac::InputAction::ButtonA: // botoes chegam por interrupcao (onButton), nao por aqui
                    case pac::InputAction::ButtonB: break;
                    case pac::InputAction::Quit: irq.raise(pac::Irq::Quit); break;
                    default: // inclinacao: guarda no "registrador" e aciona a linha do acelerometro
                        sensorDir = static_cast<int>(a);
                        irq.raise(pac::Irq::Accel);
                        break;
                }
            }
            threads.sleepMs(2);
        }
        input.shutdown();
    });

    // --- thread de UI: gerencia as telas; com o jogo rodando fica dormindo ate o estado mudar ---
    auto gameThread = threads.createPeriodicThread({"Game", pac::prio::Game}, [&]() -> std::uint32_t {
        if (!game.isRunning()) return 0;
        for (pac::InputAction a : actions.drainEvents()) game.handleInput(a); // acoes enfileiradas pelas ISRs
        game.update();
        game.commit();
        if (!game.isRunning()) return 0;
        return game.playing() ? pac::kSleepUntilWoken : game.tickMs();
    });
    game.setUiThread(gameThread.get()); // para as ISRs e as entidades acordarem a UI

    gameThread->join();
    hardwareSim->join();
    graphicsThread->join();
    return 0;
}
