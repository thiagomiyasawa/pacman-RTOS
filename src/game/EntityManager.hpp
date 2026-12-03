#pragma once
// Gerenciador de entidades: agrupa tudo que o jogo faz com o jogador e os fantasmas.
//   - criacao dos 5 personagens (entidade + thread, uma classe por personagem) e do estado visual de cada um;
//   - configuracao a cada fase, reposicionamento, inicio e encerramento das tarefas;
//   - efeitos em grupo (assustar, reverter, acalmar fantasmas) e deteccao de colisoes;
//   - leitura do estado visual (para o quadro) e das posicoes.
// Nao conhece pontuacao, vidas nem telas: devolve o que aconteceu e o Game decide.
#include <cstddef>
#include <memory>
#include <vector>

#include "game/Difficulty.hpp"
#include "game/GameState.hpp"
#include "game/Level.hpp"
#include "game/SharedEntityState.hpp"
#include "ports/IRandomAdapter.hpp"
#include "ports/IThreadAdapter.hpp"
#include "threading/characters/AmbushThread.hpp"
#include "threading/characters/ChaserThread.hpp"
#include "threading/characters/EntityThread.hpp"
#include "threading/characters/FlankThread.hpp"
#include "threading/characters/GhostThread.hpp"
#include "threading/characters/PlayerThread.hpp"
#include "threading/characters/ShyThread.hpp"

namespace pac {

class Game;

class EntityManager {
public:
    static constexpr std::size_t kCount = 5; // jogador (0) + 4 fantasmas (1..4)

    /**
     * Cria os personagens (ociosos ate start()). Todos compartilham `maze` e cada um escreve so no proprio estado visual.
     * Parametro game: dono, passado as threads. threads/random/direction/maze devem viver mais que o gerenciador.
     */
    EntityManager(Game& game, IThreadAdapter& threads, IRandomAdapter& random, const DesiredDirection* direction,
                  SharedMaze& maze);
    /** Junta as tarefas antes de destruir os personagens. */
    ~EntityManager() { join(); }

    /** Inicia as tarefas (so depois de tudo construido e configurado). */
    void start(IThreadAdapter& threads);
    /** Junta (espera) todas as tarefas e destroi os personagens. O Game deve sinalizar o shutdown antes. */
    void join();

    /** Configura jogador e fantasmas com as posicoes do mapa e as regras de liberacao da fase. */
    void configure(const Level& level);
    /** Reposiciona todos no mapa (limpa as entidades do mapa e coloca cada uma na posicao inicial). */
    void reset(SharedMaze& maze);

    /** Retorno: periodo em ms da entidade `i` (base da dificuldade / speedFactor da entidade). */
    float periodOf(std::size_t i, const Difficulty& diff) const;

    /** Assusta todos os fantasmas. */
    void frighten();
    /** Acaba o medo de todos os fantasmas. */
    void clearFright();
    /** Inverte a direcao de todos os fantasmas (troca de modo dispersao/perseguicao). */
    void reverseGhosts();

    /**
     * Verifica colisoes jogador x fantasmas (mesma celula ou troca de posicao no mesmo passo).
     * Fantasma assustado e comido (eat()) e contado em `eaten`; fantasma normal mata o jogador.
     * Retorno: true se o jogador foi atingido (a verificacao para ali).
     */
    bool checkCollisions(int& eaten);

    /** Retorno: estado visual de cada entidade (0 = jogador, 1..4 = fantasmas). */
    std::vector<DrawInfo> drawInfos() const;
    /** Retorno: posicao do jogador. */
    Pos playerPos() const { return player_->pos(); }
    /** Retorno: posicao do fantasma perseguidor. */
    Pos chaserPos() const { return ghosts_[0]->pos(); }

private:
    /** Cria um fantasma do tipo T (indice = tamanho atual), guarda-o em threads_ e o devolve. */
    template <class T> GhostThread* addGhost(Game& game, IRandomAdapter& random) {
        auto g = std::make_unique<T>(game, random);
        GhostThread* raw = g.get();
        threads_.push_back(std::move(g));
        return raw;
    }

    std::vector<std::unique_ptr<SharedEntityState>> views_; // um por entidade
    PlayerThread* player_{nullptr};                         // donos: threads_
    std::vector<GhostThread*> ghosts_;
    std::vector<std::unique_ptr<EntityThread>> threads_;    // por ultimo: juntados antes do resto
};

} // namespace pac
