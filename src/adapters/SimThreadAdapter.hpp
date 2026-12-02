#pragma once
// Adapter de simulacao no PC. Alem de std::thread/std::mutex, cria a thread "Kernel": ela simula o
// gerenciador de threads (escalonador) do RTOS da Black Pill, num nucleo so.
//   - Toda tarefa periodica (createPeriodicThread) e registrada no Kernel.
//   - A cada instante o Kernel escolhe, entre as tarefas com o prazo vencido, a de MAIOR prioridade
//     (empate: a que rodou ha mais tempo) e a executa ate o fim do ciclo; so entao escolhe a proxima.
//     Assim so uma tarefa roda por vez (uma CPU) e a prioridade decide a ordem.
//   - O Kernel tambem cuida dos periodos (prazos absolutos) e do sono ate wake().
// Threads simples (createThread) sao "hardware": nao passam pelo Kernel.
#include <memory>

#include "ports/IThreadAdapter.hpp"

namespace pac {

class SimThreadAdapter final : public IThreadAdapter {
public:
    class Kernel; // escalonador simulado (definido no .cpp)

    SimThreadAdapter();
    ~SimThreadAdapter() override;

    std::unique_ptr<IThread> createThread(const ThreadSpec& spec, std::function<void()> body) override;
    std::unique_ptr<IThread> createPeriodicThread(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) override;
    std::unique_ptr<IMutex> createMutex() override;
    std::unique_ptr<ISemaphore> createSemaphore() override;
    void sleepMs(std::uint32_t ms) override;
    std::int64_t nowUs() override;

private:
    std::unique_ptr<Kernel> kernel_;
};

} // namespace pac
