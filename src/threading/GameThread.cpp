#include "threading/GameThread.hpp"

#include "threading/Priorities.hpp"

namespace pac {

// Cria a tarefa periodica da UI e a registra no Game.
GameThread::GameThread(Game& game, ActionQueue& actions, IThreadAdapter& threads)
    : game_(game), actions_(actions) {
    thread_ = threads.createPeriodicThread({"Game", prio::Game}, [this] { return cycle(); });
    game_.setUiThread(thread_.get()); // para as ISRs e as entidades acordarem a UI
}

void GameThread::join() {
    thread_->join();
}

// Trata as acoes das ISRs, atualiza e confirma (commit) o estado; decide quando rodar de novo.
std::uint32_t GameThread::cycle() {
    if (!game_.isRunning()) return 0;
    for (InputAction a : actions_.drainEvents()) game_.handleInput(a); // acoes enfileiradas pelas ISRs
    if (!game_.playing()) game_.update(); // as telas avancam no passo logico; jogando, quem anda sao as entidades
    game_.commit();                       // coleta e posta o quadro para a thread grafica
    if (!game_.isRunning()) return 0;
    return game_.playing() ? kFrameMs : game_.tickMs();
}

} // namespace pac
