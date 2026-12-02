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
    // Porcentagem (0..100) de pontos/pastilhas ja comidos desde o inicio da fase.
    float collectedPercent() const {
        return totalDots_ > 0 ? 100.0f * static_cast<float>(totalDots_ - dots_) / static_cast<float>(totalDots_) : 0.0f;
    }

    // Camada de ocupacao: cada celula guarda um bitmask dos personagens (id 0..7) que estao nela.
    // Os personagens se movem ALTERANDO o mapa: moveEntity tira o id da celula de origem e poe na de destino.
    void clearEntities() { occ_.assign(static_cast<size_t>(w_) * h_, 0); ethereal_ = 0; }
    void place(int id, int x, int y) { occ_[idx(x, y)] |= static_cast<unsigned char>(1u << id); }
    // Move `id` de (fx,fy) para (tx,ty) se o destino for passavel (x faz wrap). false = bloqueado, nada muda.
    // `avoidGhosts`: tambem recusa o movimento se outro FANTASMA (ids 1..4) ja estiver no destino.
    bool moveEntity(int id, int fx, int fy, int tx, int ty, bool door, bool avoidGhosts = false);
    // Ha um fantasma SOLIDO, que nao seja `exceptId`, na celula? (x faz wrap; fora do mapa = false)
    bool ghostAt(int x, int y, int exceptId) const {
        if (w_ == 0 || y < 0 || y >= h_) return false;
        return (occ_[idx(x, y)] & kGhostMask & ~ethereal_ & ~(1u << exceptId)) != 0;
    }
    // Fantasma "etereo" (olhos voltando para a casa): nao bloqueia nem e bloqueado por outros fantasmas.
    void setGhostSolid(int id, bool solid) {
        if (solid) ethereal_ &= ~(1u << id);
        else ethereal_ |= (1u << id);
    }
    static constexpr unsigned kGhostMask = 0x1E; // ids 1..4 (o 0 e o jogador)
    unsigned char occupants(int x, int y) const { return occ_[idx(x, y)]; }

    // ITileSource
    int tileWidth() const override { return w_; }
    int tileHeight() const override { return h_; }
    char tile(int x, int y) const override { return grid_[y][x]; }

private:
    size_t idx(int x, int y) const { return static_cast<size_t>(y) * w_ + ((x % w_ + w_) % w_); }

    std::vector<unsigned char> occ_;  // ocupacao por celula (bitmask de personagens)
    unsigned ethereal_{0};            // fantasmas atravessaveis (comidos), bitmask de ids
    std::vector<std::string> layout_; // mapa original (sem marcadores)
    std::vector<std::string> grid_;   // estado atual (pontos comidos viram ' ')
    int w_{0}, h_{0};
    Cell player_{};
    Cell spawn_[4]{};
    int dots_{0};
    int totalDots_{0}; // pontos + pastilhas no inicio da fase
};

} // namespace pac
