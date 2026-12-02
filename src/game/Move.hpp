#pragma once
// Proximo movimento de uma entidade: a entidade DECIDE (thread propria), o Game EXECUTA.
namespace pac {

struct Move {
    int dir{-1};          // indice de direcao para andar uma celula; -1 = fica parado
    bool setDir{false};   // muda a direcao atual (mesmo sem andar)
    int newDx{0}, newDy{0};
    char ate{0};          // '.' / 'o' se a entidade comeu algo no mapa compartilhado (para o Game pontuar)
    int event{0};       // evento especifico da entidade (ex.: transicao de modo do fantasma)
};

} // namespace pac
