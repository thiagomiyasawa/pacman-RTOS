// Composition root: unico lugar que sabe quais adapters concretos estao em uso
// e de onde vem os mapas.
//
// Uso: chomper [pasta_ou_arquivos_de_mapa...]
//   sem argumentos: carrega todos os maps/*.txt; a cada fase um deles e sorteado.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "adapters/SDL2GraphicsAdapter.hpp"
#include "adapters/SDL2InputAdapter.hpp"
#include "game/Game.hpp"
#include "game/Maze.hpp"
#include "graphics/GraphicsManager.hpp"
#include "input/InputManager.hpp"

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

    pac::Game game(std::move(mazes));

    pac::GraphicsManager gfx(std::make_unique<pac::SDL2GraphicsAdapter>());
    if (!gfx.init("Maze Chomper", game.windowWidth(), game.windowHeight())) {
        std::fprintf(stderr, "Falha ao iniciar o sistema grafico.\n");
        return 1;
    }
    if (!gfx.loadSprites()) std::fprintf(stderr, "Aviso: alguns sprites nao foram carregados.\n");

    // acelerometro + 2 botoes (aqui simulados pelo teclado)
    pac::InputManager input(std::make_unique<pac::SDL2InputAdapter>());
    if (!input.init()) {
        std::fprintf(stderr, "Falha ao iniciar a entrada.\n");
        return 1;
    }

    std::uint32_t last = gfx.ticksMs();
    double acc = 0.0;

    while (game.isRunning()) {
        for (pac::InputAction a : input.poll()) game.handleInput(a);

        const std::uint32_t now = gfx.ticksMs();
        acc += static_cast<double>(now - last);
        last = now;
        if (acc > 500.0) acc = 500.0; // evita "espiral da morte" apos travamentos

        while (acc >= game.tickMs()) {
            game.update();
            acc -= game.tickMs();
        }
        game.render(gfx, static_cast<float>(acc / game.tickMs()));
        gfx.delayMs(1);
    }

    input.shutdown();
    gfx.shutdown();
    return 0;
}
