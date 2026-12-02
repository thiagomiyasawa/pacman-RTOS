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

/**
 * Implementacao de IThreadAdapter para PC: threads std::thread, mutex/semaforo da biblioteca padrao e
 * um Kernel que escalona as tarefas periodicas numa CPU simulada.
 */
class SimThreadAdapter final : public IThreadAdapter {
public:
    /** Escalonador simulado (definido no .cpp). */
    class Kernel; // escalonador simulado (definido no .cpp)

    /** Construtor: cria e inicia a thread do Kernel. */
    SimThreadAdapter();
    /** Destrutor: encerra o Kernel. */
    ~SimThreadAdapter() override;

    /**
     * Cria uma thread simples (std::thread), fora do Kernel; spec e ignorado.
     * Parametro spec: nome/prioridade (nao usado). Parametro body: corpo da thread.
     * Retorno: handle da thread.
     */
    std::unique_ptr<IThread> createThread(const ThreadSpec& spec, std::function<void()> body) override;
    /**
     * Registra uma tarefa periodica no Kernel e cria a thread que executa os ciclos quando ele mandar.
     * Parametro spec: nome e prioridade. Parametro cycle: ciclo; retorna ms ate o proximo (0 = fim,
     * kSleepUntilWoken = dormir ate wake()).
     * Retorno: handle da tarefa.
     */
    std::unique_ptr<IThread> createPeriodicThread(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) override;
    /** Retorno: mutex baseado em std::mutex. */
    std::unique_ptr<IMutex> createMutex() override;
    /** Retorno: semaforo contador baseado em mutex + variavel de condicao. */
    std::unique_ptr<ISemaphore> createSemaphore() override;
    /**
     * Dorme a thread atual (std::this_thread::sleep_for).
     * Parametro ms: duracao em milissegundos.
     */
    void sleepMs(std::uint32_t ms) override;
    /** Retorno: tempo de std::chrono::steady_clock em microssegundos. */
    std::int64_t nowUs() override;

private:
    std::unique_ptr<Kernel> kernel_;
};

} // namespace pac
