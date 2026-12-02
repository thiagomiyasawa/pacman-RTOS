#pragma once
// ESQUELETO (nao testado, nao faz parte do build do PC) do adapter de threads para a Black Pill (STM32F411)
// com FreeRTOS. Para portar: compile este header no projeto da placa e, no main da placa, troque
//     pac::SimThreadAdapter threads;   ->   pac::FreeRTOSThreadAdapter threads;
// O resto do jogo so conhece IThreadAdapter.
//
// Notas:
//  - Prioridades: o ThreadSpec usa "maior = mais urgente", igual ao FreeRTOS (limite: configMAX_PRIORITIES - 1).
//  - O escalonamento (prioridade/periodo) e feito pelo proprio FreeRTOS; a thread Kernel da simulacao nao existe aqui.
//  - Configure configSUPPORT_DYNAMIC_ALLOCATION=1 e stack suficiente (kStackWords) para as tarefas de entidade.
//  - Fantasmas com a MESMA prioridade: ligue configUSE_TIME_SLICING=1 para revezamento round-robin.
#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

#include "ports/IThreadAdapter.hpp"

namespace pac {

/** Implementacao de IThreadAdapter sobre FreeRTOS (tarefas, semaforos e notificacoes). */
class FreeRTOSThreadAdapter final : public IThreadAdapter {
public:
    /**
     * Cria uma tarefa FreeRTOS (xTaskCreate) que executa body.
     * Parametro spec: nome e prioridade. Parametro body: corpo da tarefa.
     * Retorno: handle da tarefa.
     */
    std::unique_ptr<IThread> createThread(const ThreadSpec& spec, std::function<void()> body) override {
        return std::make_unique<Task>(spec, std::move(body));
    }
    /**
     * Cria uma tarefa que chama cycle em laco, dormindo ate o prazo absoluto (ou notificacao).
     * Parametro spec: nome e prioridade. Parametro cycle: ciclo; devolve ms ate o proximo
     * (0 = encerrar, kSleepUntilWoken = dormir ate wake()).
     * Retorno: handle da tarefa.
     */
    // O escalonador e o do FreeRTOS: cada tarefa dorme ate o proprio prazo (absoluto, sem deriva) ou ate
    // receber uma notificacao (wake), e o kernel acorda a de maior prioridade.
    std::unique_ptr<IThread> createPeriodicThread(const ThreadSpec& spec, std::function<std::uint32_t()> cycle) override {
        return createThread(spec, [cycle = std::move(cycle)] {
            TickType_t deadline = xTaskGetTickCount();
            for (;;) {
                const std::uint32_t ms = cycle();
                if (ms == 0) return;
                TickType_t timeout = portMAX_DELAY; // kSleepUntilWoken: so wake() acorda
                if (ms != kSleepUntilWoken) {
                    deadline += pdMS_TO_TICKS(ms);
                    const TickType_t now = xTaskGetTickCount();
                    timeout = (deadline - now < portMAX_DELAY / 2) ? deadline - now : 0; // atrasada: roda ja
                }
                // dorme ate o prazo; uma notificacao (wake) interrompe o sono
                if (ulTaskNotifyTake(pdTRUE, timeout) != 0 && ms == kSleepUntilWoken) deadline = xTaskGetTickCount();
            }
        });
    }
    /** Retorno: mutex FreeRTOS. */
    std::unique_ptr<IMutex> createMutex() override { return std::make_unique<Mutex>(); }
    /** Retorno: semaforo contador FreeRTOS (inicia em 0). */
    std::unique_ptr<ISemaphore> createSemaphore() override { return std::make_unique<Semaphore>(); }
    /**
     * Bloqueia a tarefa atual (vTaskDelay).
     * Parametro ms: duracao em milissegundos.
     */
    void sleepMs(std::uint32_t ms) override { vTaskDelay(pdMS_TO_TICKS(ms)); }
    /** Retorno: tempo desde o inicio do escalonador, em microssegundos, derivado do tick. */
    std::int64_t nowUs() override { return static_cast<std::int64_t>(xTaskGetTickCount()) * 1000000 / configTICK_RATE_HZ; }

private:
    static constexpr configSTACK_DEPTH_TYPE kStackWords = 1024;

    /** Mutex sobre xSemaphoreCreateMutex. */
    class Mutex final : public IMutex {
    public:
        /** Cria o mutex FreeRTOS. */
        Mutex() : h_(xSemaphoreCreateMutex()) {}
        /** Destroi o mutex. */
        ~Mutex() override { vSemaphoreDelete(h_); }
        /** Bloqueia ate obter o mutex. */
        void lock() override { xSemaphoreTake(h_, portMAX_DELAY); }
        /** Libera o mutex. */
        void unlock() override { xSemaphoreGive(h_); }

    private:
        SemaphoreHandle_t h_;
    };

    /** Semaforo contador sobre xSemaphoreCreateCounting. */
    class Semaphore final : public ISemaphore {
    public:
        /** Cria o semaforo com valor 0 e contagem maxima 0x7FFF. */
        Semaphore() : h_(xSemaphoreCreateCounting(0x7FFF, 0)) {}
        /** Destroi o semaforo. */
        ~Semaphore() override { vSemaphoreDelete(h_); }
        /** Incrementa o semaforo (contexto de tarefa). */
        void give() override { xSemaphoreGive(h_); }
        /** Incrementa o semaforo a partir de ISR e pede troca de contexto se uma tarefa mais prioritaria acordou. */
        void giveFromIsr() override {
            BaseType_t woken = pdFALSE;
            xSemaphoreGiveFromISR(h_, &woken);
            portYIELD_FROM_ISR(woken);
        }
        /** Bloqueia ate poder decrementar o semaforo. */
        void take() override { xSemaphoreTake(h_, portMAX_DELAY); }

    private:
        SemaphoreHandle_t h_;
    };

    /** Handle de uma tarefa FreeRTOS; join() espera pelo semaforo binario done_. */
    class Task final : public IThread {
    public:
        /**
         * Cria a tarefa.
         * Parametro spec: nome e prioridade. Parametro body: corpo executado pela tarefa.
         */
        Task(const ThreadSpec& spec, std::function<void()> body)
            : body_(std::move(body)), done_(xSemaphoreCreateBinary()) {
            xTaskCreate(&Task::entry, spec.name, kStackWords, this, static_cast<UBaseType_t>(spec.priority), &handle_);
        }
        /** Notifica a tarefa para acordar do sono (usa a variante de ISR quando necessario). */
        void wake() override { // acorda a tarefa que dorme (seguro de ISR)
            if (xPortIsInsideInterrupt()) {
                BaseType_t woken = pdFALSE;
                vTaskNotifyGiveFromISR(handle_, &woken);
                portYIELD_FROM_ISR(woken);
            } else {
                xTaskNotifyGive(handle_);
            }
        }
        /** Espera o corpo terminar (so na primeira chamada). */
        void join() override { // espera o corpo terminar
            if (!joined_) { xSemaphoreTake(done_, portMAX_DELAY); joined_ = true; }
        }
        /** Destrutor: espera o fim da tarefa e libera o semaforo. */
        ~Task() override { join(); vSemaphoreDelete(done_); }

    private:
        /**
         * Ponto de entrada da tarefa FreeRTOS: roda o corpo, sinaliza done_ e se auto-deleta.
         * Parametro self: ponteiro para o Task.
         */
        static void entry(void* self) {
            auto* t = static_cast<Task*>(self);
            t->body_();
            xSemaphoreGive(t->done_);
            vTaskDelete(nullptr);
        }
        std::function<void()> body_;
        SemaphoreHandle_t done_;
        TaskHandle_t handle_{nullptr};
        bool joined_{false};
    };
};

} // namespace pac
