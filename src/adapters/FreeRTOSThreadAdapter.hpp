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

class FreeRTOSThreadAdapter final : public IThreadAdapter {
public:
    std::unique_ptr<IThread> createThread(const ThreadSpec& spec, std::function<void()> body) override {
        return std::make_unique<Task>(spec, std::move(body));
    }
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
    std::unique_ptr<IMutex> createMutex() override { return std::make_unique<Mutex>(); }
    std::unique_ptr<ISemaphore> createSemaphore() override { return std::make_unique<Semaphore>(); }
    void sleepMs(std::uint32_t ms) override { vTaskDelay(pdMS_TO_TICKS(ms)); }
    std::int64_t nowUs() override { return static_cast<std::int64_t>(xTaskGetTickCount()) * 1000000 / configTICK_RATE_HZ; }

private:
    static constexpr configSTACK_DEPTH_TYPE kStackWords = 1024;

    class Mutex final : public IMutex {
    public:
        Mutex() : h_(xSemaphoreCreateMutex()) {}
        ~Mutex() override { vSemaphoreDelete(h_); }
        void lock() override { xSemaphoreTake(h_, portMAX_DELAY); }
        void unlock() override { xSemaphoreGive(h_); }

    private:
        SemaphoreHandle_t h_;
    };

    class Semaphore final : public ISemaphore {
    public:
        Semaphore() : h_(xSemaphoreCreateCounting(0x7FFF, 0)) {}
        ~Semaphore() override { vSemaphoreDelete(h_); }
        void give() override { xSemaphoreGive(h_); }
        void giveFromIsr() override {
            BaseType_t woken = pdFALSE;
            xSemaphoreGiveFromISR(h_, &woken);
            portYIELD_FROM_ISR(woken);
        }
        void take() override { xSemaphoreTake(h_, portMAX_DELAY); }

    private:
        SemaphoreHandle_t h_;
    };

    class Task final : public IThread {
    public:
        Task(const ThreadSpec& spec, std::function<void()> body)
            : body_(std::move(body)), done_(xSemaphoreCreateBinary()) {
            xTaskCreate(&Task::entry, spec.name, kStackWords, this, static_cast<UBaseType_t>(spec.priority), &handle_);
        }
        void wake() override { // acorda a tarefa que dorme (seguro de ISR)
            if (xPortIsInsideInterrupt()) {
                BaseType_t woken = pdFALSE;
                vTaskNotifyGiveFromISR(handle_, &woken);
                portYIELD_FROM_ISR(woken);
            } else {
                xTaskNotifyGive(handle_);
            }
        }
        void join() override { // espera o corpo terminar
            if (!joined_) { xSemaphoreTake(done_, portMAX_DELAY); joined_ = true; }
        }
        ~Task() override { join(); vSemaphoreDelete(done_); }

    private:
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
