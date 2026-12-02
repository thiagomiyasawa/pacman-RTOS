#pragma once
// PORT de threads: tudo que o jogo precisa do sistema operacional / RTOS para ter concorrencia.
// O jogo NUNCA usa std::thread / std::mutex / sleep diretamente: so esta interface.
//   - PC (simulacao):   adapters/SimThreadAdapter  -> std::thread + uma thread "Kernel" que simula o
//                       escalonador do RTOS (prioridades, periodos, uma CPU)
//   - Black Pill:       adapters/FreeRTOSThreadAdapter (esqueleto) -> xTaskCreate / semaforos do FreeRTOS
// Os primitivos foram escolhidos para existir nos dois mundos (no FreeRTOS nao ha variavel de condicao:
// a sincronizacao entre threads e feita com semaforos).
#include <cstdint>
#include <functional>
#include <memory>

namespace pac {

struct ThreadSpec {
    const char* name{"task"}; // deve viver para sempre (literal)
    int priority{1};          // maior = mais urgente (ver threading/Priorities.hpp)
};

// Valor de retorno de um ciclo periodico: "durma ate alguem chamar wake()".
constexpr std::uint32_t kSleepUntilWoken = 0xFFFFFFFFu;

class IThread {
public:
    virtual ~IThread() = default;
    virtual void join() = 0; // espera o corpo terminar (pode ser chamado mais de uma vez)
    // Acorda uma thread periodica que esta dormindo (kSleepUntilWoken): ela roda o proximo ciclo logo.
    // Seguro para chamar de qualquer thread e de ISR (na placa: notificacao de tarefa). Nao faz nada
    // se a thread nao estiver dormindo para sempre. Um wake() durante o ciclo vale para o proximo sono.
    virtual void wake() = 0;
};

// Exclusao mutua. Satisfaz BasicLockable: use std::lock_guard<IMutex>.
class IMutex {
public:
    virtual ~IMutex() = default;
    virtual void lock() = 0;
    virtual void unlock() = 0;
};

// Semaforo contador, comeca em 0: give() incrementa, take() bloqueia ate poder decrementar.
class ISemaphore {
public:
    virtual ~ISemaphore() = default;
    virtual void give() = 0;
    virtual void giveFromIsr() = 0; // versao segura para rotina de interrupcao (xSemaphoreGiveFromISR)
    virtual void take() = 0;
};

class IThreadAdapter {
public:
    virtual ~IThreadAdapter() = default;

    // Thread simples (hardware simulado, despachante de ISRs...): roda o corpo ate o fim.
    virtual std::unique_ptr<IThread> createThread(const ThreadSpec& spec, std::function<void()> body) = 0;

    // Tarefa periodica, gerenciada pelo ESCALONADOR do adapter: ele chama `cycle` repetidamente. `cycle`
    // faz UM ciclo de trabalho e devolve quantos ms esperar ate o proximo (0 = encerrar;
    // kSleepUntilWoken = dormir ate wake()). O escalonador cuida de quando cada tarefa roda: prazos
    // absolutos (sem deriva), uma tarefa por vez, a de maior prioridade primeiro (empate: revezam).
    virtual std::unique_ptr<IThread> createPeriodicThread(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) = 0;

    virtual std::unique_ptr<IMutex> createMutex() = 0;
    virtual std::unique_ptr<ISemaphore> createSemaphore() = 0;
    virtual void sleepMs(std::uint32_t ms) = 0;
    virtual std::int64_t nowUs() = 0; // relogio monotonico em microssegundos
};

} // namespace pac
