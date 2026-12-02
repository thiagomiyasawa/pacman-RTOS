#include "threading/GraphicsThread.hpp"

#include <cstdio>

#include "threading/Priorities.hpp"

namespace pac {

GraphicsThread::GraphicsThread(Game& game, IThreadAdapter& threads, AdapterFactory makeAdapter, std::string title)
    : game_(game), makeAdapter_(std::move(makeAdapter)), title_(std::move(title)), ready_(threads.createSemaphore()) {
    thread_ = threads.createPeriodicThread({"Graphics", prio::Graphics}, [this] { return cycle(); });
}

bool GraphicsThread::waitReady() {
    ready_->take();
    return ok_;
}

void GraphicsThread::join() {
    thread_->join();
}

std::uint32_t GraphicsThread::cycle() {
    if (!gfx_) { // 1o ciclo: cria a janela
        gfx_ = std::make_unique<GraphicsManager>(makeAdapter_());
        if (!gfx_->init(title_, game_.windowWidth(), game_.windowHeight())) {
            std::fprintf(stderr, "Falha ao iniciar o sistema grafico.\n");
            gfx_.reset();
            ready_->give();
            return 0;
        }
        if (!gfx_->loadSprites()) std::fprintf(stderr, "Aviso: alguns sprites nao foram carregados.\n");
        gfx_->attachFrames(&game_.frames());
        gfx_->attachMap(&game_.map());               // o proprio gerenciador coleta o estado do mapa
        gfx_->attachEntities(game_.entityViews());   // e o de cada entidade (so ela escreve no seu)
        ok_ = true;
        ready_->give();
        return 1;
    }
    if (!game_.isRunning()) {
        gfx_->shutdown();
        gfx_.reset();
        return 0;
    }
    gfx_->pumpEvents();
    gfx_->render();
    return 1;
}

} // namespace pac
