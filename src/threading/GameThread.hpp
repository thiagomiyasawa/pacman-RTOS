#pragma once
// Thread do jogo (prioridade prio::Game): gerencia as telas (menu, pausa, pronto, morte, vitoria, fim de
// jogo) e e a PRODUTORA de quadros: a cada ciclo coleta o que a tela precisa (estado, mapa, entidades) e
// posta o quadro na fila que a thread grafica consome. As tarefas das entidades fazem o jogo andar.
#include <cstdint>
#include <memory>

#include "game/Game.hpp"
#include "ports/IThreadAdapter.hpp"
#include "threading/ActionQueue.hpp"

namespace pac {

/** Tarefa periodica da UI: trata as acoes enfileiradas pelas ISRs, atualiza e publica o estado. */
class GameThread {
public:
    /**
     * Cria a tarefa e a registra no Game (setUiThread) para que ISRs e entidades possam acorda-la.
     *
     * Parametro game: jogo a gerenciar (deve viver mais que esta thread).
     * Parametro actions: fila de eventos preenchida pelas ISRs (deve viver mais que esta thread).
     * Parametro threads: adapter que cria a tarefa periodica.
     */
    GameThread(Game& game, ActionQueue& actions, IThreadAdapter& threads);

    /** Espera a tarefa terminar (o jogo encerrou). */
    void join();

private:
    /**
     * Um ciclo da UI: drena os eventos, chama Game::update() e Game::commit().
     *
     * Retorno: ms ate o proximo ciclo; 0 = encerrar (jogo terminou); kFrameMs enquanto o jogo roda
     * (taxa de quadros); tickMs() nas telas (menu, pausa...), cujo tempo logico anda a esse passo.
     */
    std::uint32_t cycle();

    static constexpr std::uint32_t kFrameMs = 16; // periodo de postagem de quadros com o jogo rodando

    Game& game_;
    ActionQueue& actions_;
    std::unique_ptr<IThread> thread_; // por ultimo: a tarefa so comeca com o resto ja construido
};

} // namespace pac
