#pragma once
// PORT de numeros aleatorios: o jogo nao sabe de onde vem a aleatoriedade.
// O adapter e uma FABRICA: cada instancia que precisa de sorteios (o Game, cada fantasma) pede o seu
// proprio gerador (IRandom), independente dos demais e usado por uma unica tarefa (sem lock).
// No PC pode ser std::mt19937; na Black Pill, um xorshift semeado por um contador de timer ou ADC solto
// (o STM32F411 nao tem RNG de hardware e nao ha relogio de parede).
#include <cstdint>
#include <memory>

namespace pac {

/** Um gerador de numeros aleatorios. Nao e thread-safe: use uma instancia por tarefa. */
class IRandom {
public:
    virtual ~IRandom() = default;

    /** Retorno: proximo numero pseudoaleatorio de 32 bits. */
    virtual std::uint32_t next() = 0;

    /**
     * Sorteia um inteiro no intervalo fechado [lo, hi].
     *
     * Parametro lo: menor valor possivel. Parametro hi: maior valor possivel (hi >= lo).
     * Retorno: valor em [lo, hi]; se hi <= lo, devolve lo.
     */
    int range(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(next() % static_cast<std::uint32_t>(hi - lo + 1));
    }
};

/** Interface da fabrica de geradores. */
class IRandomAdapter {
public:
    virtual ~IRandomAdapter() = default;

    /**
     * Cria um gerador novo, com semente propria (diferente dos criados antes).
     *
     * Retorno: gerador independente; quem o recebe e o dono.
     */
    virtual std::unique_ptr<IRandom> create() = 0;
};

} // namespace pac
