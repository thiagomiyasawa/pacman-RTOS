#pragma once
// ESQUELETO (nao testado, nao faz parte do build do PC) do adapter de numeros aleatorios para a Black Pill
// (STM32F411). Para portar: compile este header no projeto da placa e, no main da placa, troque
//     pac::StdRandomAdapter random;   ->   pac::BlackPillRandomAdapter random;
// O resto do jogo so conhece IRandomAdapter/IRandom.
//
// Notas:
//  - O F411 NAO tem RNG de hardware (o F407 tem) e nao ha relogio de parede (time() nao serve). A
//    aleatoriedade vem de um xorshift32 por instancia, semeado por fontes de "entropia" do hardware.
//  - Fontes de semente (misturadas em seed()):
//      * DWT->CYCCNT: contador de ciclos da CPU (habilitar em hwInit); o instante de leitura muda a cada
//        execucao porque depende do tempo humano ate o aperto de botao / do escalonador.
//      * addEntropy(): chame-a de uma ISR (ex.: no 1o aperto de botao, com o valor do contador de timer)
//        ou apos ler um ADC solto/o acelerometro; cada valor e acumulado na semente.
//      * contador interno: garante que dois create() seguidos recebam sementes DIFERENTES.
//  - Cada IRandom e usado por uma unica tarefa (sem lock). O create() roda na tarefa de UI; o estado da
//    fabrica (contador/entropia) e protegido por uma secao critica curta.
#include <cstdint>

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx.h" // CMSIS: DWT, CoreDebug

#include "ports/IRandomAdapter.hpp"

namespace pac {

/** Gerador xorshift32 (rapido, sem alocacao, 4 bytes de estado). */
class XorShiftRandom final : public IRandom {
public:
    /** Parametro seed: semente; 0 e invalido para o xorshift (vira 1). */
    explicit XorShiftRandom(std::uint32_t seed) : state_(seed ? seed : 1u) {}
    /** Retorno: proximo numero de 32 bits. */
    std::uint32_t next() override {
        std::uint32_t x = state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return state_ = x;
    }

private:
    std::uint32_t state_;
};

/** Fabrica de XorShiftRandom semeados pelo hardware da Black Pill. */
class BlackPillRandomAdapter final : public IRandomAdapter {
public:
    /** Liga o contador de ciclos da CPU (DWT->CYCCNT), usado como fonte de semente. */
    BlackPillRandomAdapter() {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }

    /**
     * Acrescenta entropia externa a semente (seguro de ISR). Chame com valores que variam de uma
     * execucao para outra: contador de timer no 1o aperto de botao, leitura de ADC solto, acelerometro.
     * Parametro value: valor "imprevisivel" lido do hardware.
     */
    void addEntropy(std::uint32_t value) {
        const UBaseType_t saved = taskENTER_CRITICAL_FROM_ISR();
        entropy_ = mix(entropy_ ^ value);
        taskEXIT_CRITICAL_FROM_ISR(saved);
    }

    /** Retorno: novo gerador com semente propria (entropia + ciclos da CPU + contador de criacoes). */
    std::unique_ptr<IRandom> create() override {
        taskENTER_CRITICAL();
        const std::uint32_t seed = mix(entropy_ ^ DWT->CYCCNT ^ (++counter_ * 0x9E3779B9u));
        entropy_ = seed; // encadeia: a proxima semente depende desta
        taskEXIT_CRITICAL();
        return std::make_unique<XorShiftRandom>(seed);
    }

private:
    /** Embaralha os bits (finalizador do murmurhash3) para que entradas parecidas gerem sementes distantes. */
    static std::uint32_t mix(std::uint32_t h) {
        h ^= h >> 16;
        h *= 0x85EBCA6Bu;
        h ^= h >> 13;
        h *= 0xC2B2AE35u;
        h ^= h >> 16;
        return h;
    }

    std::uint32_t entropy_{0x1234ABCDu}; // acumulador de entropia (qualquer valor inicial)
    std::uint32_t counter_{0};
};

} // namespace pac
