#pragma once
// Lista central de prioridades (maior = mais urgente).
// Tarefas: escalonadas pelo Kernel do SimThreadAdapter (ou pelo FreeRTOS na Black Pill).
// ISRs: SimInterruptAdapter. Os dois espacos sao independentes: uma ISR sempre preempta qualquer tarefa.
namespace pac::prio {

// ---- threads (tarefas) ----
constexpr int Input = 6;    // leitura de perifericos (acelerometro por polling): acima do jogador, dado sempre fresco
constexpr int Game = 5;    // thread de UI: menus, pausa, fim de jogo (dorme com o jogo rodando)
constexpr int Player = 4;   // entidade do jogador
constexpr int Ghost = 3;    // os 4 fantasmas: mesma prioridade (empate = revezam)
constexpr int Graphics = 1; // desenho: segundo plano
constexpr int Isr = 10;     // thread "NVIC" da simulacao de interrupcoes (fora do escalonador das tarefas)

} // namespace pac::prio

// ---- interrupcoes (ISRs) ----
namespace pac::irqprio {

constexpr int Timer = 4;  // tick do jogo: nao pode atrasar
constexpr int Quit = 3;
constexpr int Button = 3; // botoes A e B
constexpr int Accel = 2;  // acelerometro: dado novo (o mais recente vale)

} // namespace pac::irqprio
