#pragma once
// ADAPTER de numeros aleatorios para PC: cada gerador e um std::mt19937 semeado por std::random_device.
// (Na Black Pill, trocar por um adapter cujos geradores sejam semeados por timer/ADC.)
#include <random>

#include "ports/IRandomAdapter.hpp"

namespace pac {

/** Gerador para PC: um mt19937 proprio (nao compartilhado, portanto sem mutex). */
class StdRandom final : public IRandom {
public:
    /** Parametro seed: semente do gerador. */
    explicit StdRandom(std::uint32_t seed) : rng_(seed) {}
    /** Retorno: proximo numero de 32 bits do mt19937. */
    std::uint32_t next() override { return rng_(); }

private:
    std::mt19937 rng_;
};

/** Fabrica de StdRandom. */
class StdRandomAdapter final : public IRandomAdapter {
public:
    /** Retorno: novo gerador semeado por std::random_device. */
    std::unique_ptr<IRandom> create() override { return std::make_unique<StdRandom>(std::random_device{}()); }
};

} // namespace pac
