// Composition root: unico lugar que sabe quais adapters concretos estao em uso
// e de onde vem os mapas.
//
// A fonte dos mapas (embutidos ou arquivos) e escolhida no codigo, em main(); a cada fase um mapa e sorteado.
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "adapters/EmbeddedMapAdapter.hpp"
#include "adapters/FileMapAdapter.hpp"
#include "adapters/SDL2GraphicsAdapter.hpp"
#include "adapters/SDL2InputAdapter.hpp"
#include "adapters/SimInterruptAdapter.hpp"
#include "adapters/SimThreadAdapter.hpp"
#include "adapters/StdRandomAdapter.hpp"
#include "game/Game.hpp"
#include "game/Maze.hpp"
#include "threading/ActionQueue.hpp"
#include "threading/GameThread.hpp"
#include "threading/GraphicsThread.hpp"
#include "threading/InputThread.hpp"

/**
 * Ponto de entrada e "composition root" do jogo.
 *
 * Fluxo:
 *  1. Carrega os mapas (IMapAdapter: FileMapAdapter ou EmbeddedMapAdapter + Maze::loadFromText); mapas invalidos
 *     sao ignorados com aviso, e se nenhum for valido o programa termina com erro.
 *  2. Cria os adapters (threads, interrupcoes), a fila de acoes e o Game.
 *  3. Cria a GraphicsThread (dona da janela SDL) e aguarda ela terminar a inicializacao;
 *     aborta se falhar.
 *  4. Inicia a InputThread: inicializa a entrada, registra as ISRs (botoes A/B, Quit, acelerometro)
 *     e cria a thread HwSim, que simula o hardware varrendo o teclado.
 *  5. Cria a GameThread (UI/estados) e aguarda o termino de todas as threads.
 *
 * Retorno: 0 em execucao normal; 1 se nao ha mapas validos ou se grafico/entrada
 *         falharam ao iniciar.
 */
int main() {
    // Fonte dos mapas (port IMapAdapter): troque aqui o adapter concreto.
    //   EmbeddedMapAdapter - mapas compilados no executavel (gerados de maps/*.txt)
    //   FileMapAdapter     - le do disco, ex.: pac::FileMapAdapter mapSource({"maps"}); (pastas e/ou arquivos)
    pac::EmbeddedMapAdapter mapSource;

    std::vector<pac::Maze> mazes;
    for (const pac::MapSource& src : mapSource.loadAll()) {
        pac::Maze maze;
        std::string error;
        if (maze.loadFromText(src.text, error)) {
            mazes.push_back(std::move(maze));
            std::printf("mapa carregado: %s\n", src.name.c_str());
        } else {
            std::fprintf(stderr, "Aviso - mapa ignorado: %s: %s\n", src.name.c_str(), error.c_str());
        }
    }
    if (mazes.empty()) {
        std::fprintf(stderr, "Erro: nenhum mapa valido encontrado (embutidos ou argumentos).\n");
        return 1;
    }

    pac::StdRandomAdapter random; // trocar por um adapter semeado por timer/ADC ao portar para a Black Pill
    pac::SimThreadAdapter threads; // trocar por FreeRTOSThreadAdapter ao portar para a Black Pill
    pac::SimInterruptAdapter irq(threads); // trocar pelo adapter de EXTI da Black Pill
    pac::ActionQueue actions(irq); // ISRs de entrada -> thread de UI (botoes) e -> Player (direcao)
    pac::Game game(std::move(mazes), &actions.direction(), threads, random); // o Player le a inclinacao direto, sem passar pelo Game

    // Threads do sistema. As tarefas sao do escalonador do IThreadAdapter (thread Kernel na simulacao),
    // que decide quando cada uma roda (periodo e prioridade):
    //   GameThread     - UI: menus, pausa, pronto, morte, vitoria, fim de jogo; DORME enquanto o jogo roda
    //   Player e 4 fantasmas - criados pelo Game; cada um anda no proprio periodo e aplica as regras
    //   GraphicsThread - dona da janela SDL; consome os quadros (game.frames()) postados pela thread do jogo e desenha
    //   InputThread    - dona da entrada: botoes/acelerometro sao INTERRUPCOES (ISRs); a thread HwSim so
    //                    simula o hardware que nao tem interrupcao propria no PC

    // --- thread grafica (cria a janela no 1o ciclo; aguardamos o resultado) ---
    pac::GraphicsThread graphicsThread(
        game, threads, [] { return std::make_unique<pac::SDL2GraphicsAdapter>(); }, "Maze Chomper");
    if (!graphicsThread.waitReady()) {
        graphicsThread.join();
        return 1;
    }

    // --- entrada: acelerometro + 2 botoes (aqui simulados pelo teclado) ---
    pac::InputThread inputThread(game, actions, irq, threads, std::make_unique<pac::SDL2InputAdapter>());
    if (!inputThread.start()) {
        game.requestQuit();
        graphicsThread.join();
        return 1;
    }

    // --- thread de UI: gerencia as telas; com o jogo rodando fica dormindo ate o estado mudar ---
    pac::GameThread gameThread(game, actions, threads);

    gameThread.join();
    inputThread.join();
    graphicsThread.join();
    return 0;
}
