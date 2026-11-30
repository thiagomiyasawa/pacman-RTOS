#pragma once
// Labirinto carregado de um arquivo de texto: grade, regras de passagem e caminho minimo.
// Nao desenha nada: expoe os tiles via ITileSource para o GraphicsManager.
//
// Formato do arquivo (uma linha por fileira, todas com o mesmo comprimento;
// linhas vazias e linhas iniciadas por ';' sao ignoradas):
//   #  parede            .  ponto            o  pastilha de poder
//   -  porta da casa     (espaco) vazio / tunel (nas bordas, faz wrap)
//   P  inicio do jogador (exatamente 1)
//   X  saida da casa dos fantasmas, onde o 1o fantasma nasce (exatamente 1)
//   1 2 3  posicoes iniciais dos outros fantasmas dentro da casa (exatamente 1 de cada;
//          a posicao '1' tambem e o ponto de retorno dos fantasmas comidos)
#include <string>
#include <vector>

#include "game/Direction.hpp"
#include "graphics/Scene.hpp"

namespace pac {

class Maze final : public ITileSource {
public:
    struct Cell {
        int x{0}, y{0};
    };

    // Devolve false e preenche `error` se o arquivo/texto for invalido.
    bool loadFromFile(const std::string& path, std::string& error);
    bool loadFromText(const std::string& text, std::string& error);

    void reset(); // restaura pontos e pastilhas

    int width() const { return w_; }
    int height() const { return h_; }
    Cell playerStart() const { return player_; }
    Cell ghostSpawn(int i) const { return spawn_[i]; } // 0 = saida 'X'; 1..3 = marcadores na casa
    Cell ghostExit() const { return spawn_[0]; }
    Cell ghostHome() const { return spawn_[1]; }

    bool passable(int x, int y, bool door) const;     // x faz wrap (tunel)
    int bfsDir(int sx, int sy, int tx, int ty) const; // 1o passo de um caminho minimo; -1 se chegou/sem caminho
    char consume(int x, int y);                       // devolve '.' / 'o' se havia, senao 0
    int dotsLeft() const { return dots_; }

    // ITileSource
    int tileWidth() const override { return w_; }
    int tileHeight() const override { return h_; }
    char tile(int x, int y) const override { return grid_[y][x]; }

private:
    std::vector<std::string> layout_; // mapa original (sem marcadores)
    std::vector<std::string> grid_;   // estado atual (pontos comidos viram ' ')
    int w_{0}, h_{0};
    Cell player_{};
    Cell spawn_[4]{};
    int dots_{0};
};

} // namespace pac
