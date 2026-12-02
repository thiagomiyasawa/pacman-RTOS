#pragma once
// Thread grafica (prioridade prio::Graphics): dona do GraphicsManager e da janela. O SDL exige criar e
// usar a janela sempre na mesma thread, entao tudo (criar, desenhar, destruir) acontece nos ciclos desta tarefa.
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "game/Game.hpp"
#include "graphics/GraphicsManager.hpp"
#include "ports/IGraphicsAdapter.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

/** Tarefa periodica que cria o GraphicsManager, o liga ao Game e desenha a cada ciclo. */
class GraphicsThread {
public:
    /** Fabrica do adapter grafico concreto (chamada dentro da thread, que e a dona da janela). */
    using AdapterFactory = std::function<std::unique_ptr<IGraphicsAdapter>()>;

    /**
     * Cria e inicia a tarefa.
     *
     * Parametro game: jogo de onde vem quadros, mapa e entidades (deve viver mais que esta thread).
     * Parametro threads: adapter que cria a tarefa periodica e o semaforo de inicializacao.
     * Parametro makeAdapter: fabrica do adapter grafico.
     * Parametro title: titulo da janela.
     */
    GraphicsThread(Game& game, IThreadAdapter& threads, AdapterFactory makeAdapter, std::string title);

    /**
     * Bloqueia ate a thread terminar a inicializacao (janela, sprites, ligacoes com o Game).
     *
     * Retorno: true se o sistema grafico iniciou; false se falhou (a tarefa ja encerrou).
     */
    bool waitReady();

    /** Espera a tarefa terminar. */
    void join();

private:
    /**
     * Um ciclo da thread. 1o ciclo: cria a janela, carrega sprites, liga frames/mapa/entidades e libera
     * o semaforo (tambem em caso de falha). Depois: se o jogo terminou destroi a janela e encerra; senao
     * processa eventos e desenha.
     *
     * Retorno: ms ate o proximo ciclo (1) ou 0 para encerrar.
     */
    std::uint32_t cycle();

    Game& game_;
    AdapterFactory makeAdapter_;
    std::string title_;
    std::unique_ptr<ISemaphore> ready_; // liberado ao fim da inicializacao (com ou sem sucesso)
    bool ok_{false};                    // escrito antes de ready_->give(), lido depois de take()
    std::unique_ptr<GraphicsManager> gfx_;
    std::unique_ptr<IThread> thread_;   // por ultimo: a tarefa so comeca com o resto ja construido
};

} // namespace pac
