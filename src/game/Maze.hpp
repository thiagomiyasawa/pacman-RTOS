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

/**
 * Labirinto: grade de tiles, ocupacao por personagens, regras de passagem e busca de caminho.
 */
class Maze final : public ITileSource {
public:
    /** Coordenada de uma celula da grade (x = coluna, y = linha). */
    struct Cell {
        int x{0}, y{0};
    };

    /**
     * Carrega e valida o mapa de um arquivo de texto (le o arquivo e delega a loadFromText).
     *
     * Parametro path: caminho do arquivo.
     * Parametro error: recebe a mensagem de erro (prefixada com o caminho) se falhar.
     * Retorno: true se carregou; false se o arquivo nao abriu ou o mapa e invalido.
     */
    bool loadFromFile(const std::string& path, std::string& error);
    /**
     * Interpreta e valida o mapa a partir de texto (formato descrito acima).
     *
     * Parametro text: conteudo do mapa.
     * Parametro error: recebe a mensagem de erro se o mapa for invalido.
     * Retorno: true se valido (e instalado); false caso contrario.
     */
    bool loadFromText(const std::string& text, std::string& error);

    /** Restaura pontos e pastilhas, zera a ocupacao e recalcula os contadores. */
    void reset();

    /** Retorno: largura da grade em celulas. */
    int width() const { return w_; }
    /** Retorno: altura da grade em celulas. */
    int height() const { return h_; }
    /** Retorno: celula inicial do jogador (P). */
    Cell playerStart() const { return player_; }
    /**
     * Parametro i: 0 = saida X; 1..3 = marcadores na casa dos fantasmas.
     * Retorno: celula de nascimento do fantasma i.
     */
    Cell ghostSpawn(int i) const { return spawn_[i]; }
    /** Retorno: celula de saida da casa dos fantasmas (X). */
    Cell ghostExit() const { return spawn_[0]; }
    /** Retorno: celula 1 na casa, ponto de retorno dos fantasmas comidos. */
    Cell ghostHome() const { return spawn_[1]; }

    /**
     * Diz se uma celula pode ser ocupada (x faz wrap por causa do tunel; y fora do mapa = false).
     *
     * Parametro x, y: celula consultada.
     * Parametro door: true se quem consulta pode atravessar a porta da casa.
     * Retorno: false para parede, porta sem permissao ou fora do mapa.
     */
    bool passable(int x, int y, bool door) const;
    /**
     * Busca em largura (BFS) pelo caminho minimo; a porta e atravessavel.
     *
     * Parametro sx, sy: celula de origem.
     * Parametro tx, ty: celula de destino.
     * Retorno: indice (0..3) da direcao do primeiro passo; -1 se ja chegou ou nao ha caminho.
     */
    int bfsDir(int sx, int sy, int tx, int ty) const;
    /**
     * Come o ponto/pastilha da celula, se houver (x faz wrap).
     *
     * Parametro x, y: celula.
     * Retorno: '.' ou 'o' se havia algo; 0 caso contrario.
     */
    char consume(int x, int y);
    /** Retorno: quantidade de pontos/pastilhas ainda no mapa. */
    int dotsLeft() const { return dots_; }
    // Porcentagem (0..100) de pontos/pastilhas ja comidos desde o inicio da fase.
    float collectedPercent() const {
        return totalDots_ > 0 ? 100.0f * static_cast<float>(totalDots_ - dots_) / static_cast<float>(totalDots_) : 0.0f;
    }

    // Camada de ocupacao: cada celula guarda um bitmask dos personagens (id 0..7) que estao nela.
    // Os personagens se movem ALTERANDO o mapa: moveEntity tira o id da celula de origem e poe na de destino.
    /** Remove todos os personagens da camada de ocupacao (tambem zera o estado etereo). */
    void clearEntities() { occ_.assign(static_cast<size_t>(w_) * h_, 0); ethereal_ = 0; }
    /** Coloca o personagem na celula. Parametro id: 0..7. Parametro x, y: celula. */
    void place(int id, int x, int y) { occ_[idx(x, y)] |= static_cast<unsigned char>(1u << id); }
    // Move `id` de (fx,fy) para (tx,ty) se o destino for passavel (x faz wrap). false = bloqueado, nada muda.
    // `avoidGhosts`: tambem recusa o movimento se outro FANTASMA (ids 1..4) ja estiver no destino.
    // Parametro id: personagem. Parametro fx, fy: origem. Parametro tx, ty: destino.
    // Parametro door: pode atravessar a porta da casa.
    // Retorno: true se moveu; false se bloqueado.
    bool moveEntity(int id, int fx, int fy, int tx, int ty, bool door, bool avoidGhosts = false);
    // Ha um fantasma SOLIDO, que nao seja `exceptId`, na celula? (x faz wrap; fora do mapa = false)
    // Parametro x, y: celula. Parametro exceptId: id ignorado (normalmente o proprio consultante).
    // Retorno: true se ha fantasma solido de outro id na celula.
    bool ghostAt(int x, int y, int exceptId) const {
        if (w_ == 0 || y < 0 || y >= h_) return false;
        return (occ_[idx(x, y)] & kGhostMask & ~ethereal_ & ~(1u << exceptId)) != 0;
    }
    // Fantasma "etereo" (olhos voltando para a casa): nao bloqueia nem e bloqueado por outros fantasmas.
    // Parametro id: fantasma. Parametro solid: false = etereo, true = solido.
    void setGhostSolid(int id, bool solid) {
        if (solid) ethereal_ &= ~(1u << id);
        else ethereal_ |= (1u << id);
    }
    /** Mascara de bits dos ids de fantasmas (1..4). */
    static constexpr unsigned kGhostMask = 0x1E; // ids 1..4 (o 0 e o jogador)
    /** Retorno: bitmask dos personagens presentes na celula (x faz wrap). Parametro x, y: celula. */
    unsigned char occupants(int x, int y) const { return occ_[idx(x, y)]; }

    // ITileSource: tileWidth/tileHeight = dimensoes; tile(x, y) = caractere do estado atual da grade na celula.
    int tileWidth() const override { return w_; }
    int tileHeight() const override { return h_; }
    char tile(int x, int y) const override { return grid_[y][x]; }

private:
    /** Retorno: indice linear da celula em occ_ (x faz wrap). Parametro x, y: celula. */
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
