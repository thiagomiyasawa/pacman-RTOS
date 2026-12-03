#pragma once
// Fase (level): RECURSO COMPARTILHADO que agrupa a criacao e o gerenciamento da fase atual.
//   - biblioteca de mapas e sorteio do mapa de cada fase (sem repetir o anterior);
//   - numero da fase e dificuldade correspondente;
//   - mapa em jogo (SharedMaze), compartilhado por todas as entidades;
//   - dimensoes da janela (cabem no maior mapa da biblioteca).
// Concorrencia: numero, dificuldade, indice do mapa e sorteio ficam sob um mutex proprio (lock folha: nunca
// chama codigo externo travado). Por isso difficulty() devolve COPIA, nunca referencia. A biblioteca de
// mapas e imutavel depois da construcao (leitura sem trava) e o mapa em jogo tem o mutex do SharedMaze.
#include <memory>
#include <mutex>
#include <vector>

#include "game/Difficulty.hpp"
#include "game/Maze.hpp"
#include "game/SharedMaze.hpp"
#include "ports/IRandomAdapter.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

class Level {
public:
    // Constantes de layout (pixels): tamanho da celula, alturas dos HUDs e janela minima.
    static constexpr int CELL = 20;
    static constexpr int HUD_TOP = 48;
    static constexpr int HUD_BOTTOM = 32;
    static constexpr int MIN_WINDOW_W = 560; // janela minima (menus); mapas maiores ampliam
    static constexpr int MIN_WINDOW_H = 700;

    /**
     * Parametro mazes: biblioteca de mapas (>= 1). Parametro threads: cria o mutex do mapa compartilhado.
     * Parametro random: fonte de aleatoriedade (sorteio do mapa). Ambos devem viver mais que o Level.
     */
    Level(std::vector<Maze> mazes, IThreadAdapter& threads, IRandomAdapter& random);

    /** Comeca a fase `number`: aplica a dificuldade e sorteia/instala um mapa novo (pontos intactos). */
    void start(int number);
    /** Comeca a fase seguinte. */
    void next();

    /** Retorno: numero da fase atual (comeca em 1). */
    int number() const;
    /** Retorno: copia da dificuldade da fase atual (consistente, tirada sob o mutex). */
    Difficulty difficulty() const;
    /** Retorno: mapa em jogo (recurso compartilhado). */
    SharedMaze& maze() { return maze_; }
    const SharedMaze& maze() const { return maze_; }

    /** Retorno: duracao do passo logico da fase em ms. */
    std::uint32_t tickMs() const;
    /** Retorno: % de pontos comidos para um fantasma sair da casa, ajustada pela dificuldade da fase. */
    float releasePct(float basePct) const;

    /** Retorno: largura da janela em pixels (cabe no maior mapa da biblioteca). */
    int windowWidth() const;
    /** Retorno: altura da janela em pixels (mapa + HUDs, no maior mapa da biblioteca). */
    int windowHeight() const;

private:
    /** Corpo de start() (mutex_ ja travado). */
    void startLocked(int number);
    /** Sorteia um mapa da biblioteca (diferente do anterior, se houver mais de um) e o instala (mutex_ travado). */
    void pickMaze();

    std::vector<Maze> mazes_;               // biblioteca de mapas (imutavel apos a construcao)
    SharedMaze maze_;                       // mapa em jogo: todas as entidades o alteram (mutex proprio)
    mutable std::unique_ptr<IMutex> mutex_; // protege rng_, currentMaze_, number_ e diff_
    std::unique_ptr<IRandom> rng_;          // gerador proprio (sorteio de mapa)
    int currentMaze_{-1};
    int number_{1};
    Difficulty diff_{Difficulty::forLevel(1)};
};

} // namespace pac
