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

/** Parametros de criacao de uma thread/tarefa. */
struct ThreadSpec {
    const char* name{"task"}; // deve viver para sempre (literal)
    int priority{1};          // maior = mais urgente (ver threading/Priorities.hpp)
};

/** Valor de retorno de um ciclo periodico: "durma ate alguem chamar wake()". */
constexpr std::uint32_t kSleepUntilWoken = 0xFFFFFFFFu;

/** Handle de uma thread/tarefa criada pelo adapter. */
class IThread {
public:
    virtual ~IThread() = default;

    /** Espera o corpo da thread terminar. Pode ser chamada mais de uma vez. */
    virtual void join() = 0;

    /**
     * Acorda uma thread periodica que esta dormindo (kSleepUntilWoken): ela roda o proximo ciclo
     * logo. Seguro para chamar de qualquer thread e de ISR (na placa: notificacao de tarefa). Nao
     * faz nada se a thread nao estiver dormindo para sempre. Um wake() durante o ciclo vale para o
     * proximo sono.
     */
    virtual void wake() = 0;
};

/** Exclusao mutua. Satisfaz BasicLockable: use std::lock_guard<IMutex>. */
class IMutex {
public:
    virtual ~IMutex() = default;

    /** Bloqueia ate obter a posse do mutex. */
    virtual void lock() = 0;

    /** Libera o mutex (deve ser chamada por quem o travou). */
    virtual void unlock() = 0;
};

/** Semaforo contador, comeca em 0: give() incrementa, take() bloqueia ate poder decrementar. */
class ISemaphore {
public:
    virtual ~ISemaphore() = default;

    /** Incrementa o contador e acorda um possivel esperador. */
    virtual void give() = 0;

    /** Igual a give(), mas segura para rotina de interrupcao (xSemaphoreGiveFromISR). */
    virtual void giveFromIsr() = 0;

    /** Bloqueia ate o contador ser maior que zero e entao o decrementa. */
    virtual void take() = 0;
};

/** Fabrica de primitivos de concorrencia e relogio, implementada por cada plataforma. */
class IThreadAdapter {
public:
    virtual ~IThreadAdapter() = default;

    /**
     * Cria uma thread simples (hardware simulado, despachante de ISRs...): roda o corpo ate o fim.
     *
     * Parametro spec: nome e prioridade.
     * Parametro body: funcao executada pela thread.
     * Retorno: handle da thread criada.
     */
    virtual std::unique_ptr<IThread> createThread(const ThreadSpec& spec, std::function<void()> body) = 0;

    /**
     * Cria uma tarefa periodica, gerenciada pelo ESCALONADOR do adapter: ele chama `cycle`
     * repetidamente. O escalonador cuida de quando cada tarefa roda: prazos absolutos (sem
     * deriva), uma tarefa por vez, a de maior prioridade primeiro (empate: revezam).
     *
     * Parametro spec: nome e prioridade.
     * Parametro cycle: faz UM ciclo de trabalho e devolve quantos ms esperar ate o proximo
     * (0 = encerrar; kSleepUntilWoken = dormir ate wake()).
     * Retorno: handle da tarefa criada.
     */
    virtual std::unique_ptr<IThread> createPeriodicThread(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) = 0;

    /** Retorno: novo mutex. */
    virtual std::unique_ptr<IMutex> createMutex() = 0;

    /** Retorno: novo semaforo contador com valor inicial 0. */
    virtual std::unique_ptr<ISemaphore> createSemaphore() = 0;

    /**
     * Bloqueia a thread atual.
     *
     * Parametro ms: duracao da espera em milissegundos.
     */
    virtual void sleepMs(std::uint32_t ms) = 0;

    /** Retorno: relogio monotonico em microssegundos. */
    virtual std::int64_t nowUs() = 0;
};

} // namespace pac
