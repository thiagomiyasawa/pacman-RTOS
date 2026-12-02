#pragma once
// Thread de UI do jogo (prioridade prio::Game): gerencia as telas (menu, pausa, pronto, morte, vitoria,
// fim de jogo). Com o jogo rodando (Playing) dorme ate alguem chamar Game::wakeUi(); as tarefas das
// entidades fazem o jogo andar por conta propria.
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
     * Retorno: ms ate o proximo ciclo; 0 = encerrar (jogo terminou); kSleepUntilWoken = dormir
     * enquanto o jogo roda; tickMs() = periodo de refresh das telas.
     */
    std::uint32_t cycle();

    Game& game_;
    ActionQueue& actions_;
    std::unique_ptr<IThread> thread_; // por ultimo: a tarefa so comeca com o resto ja construido
};

} // namespace pac
