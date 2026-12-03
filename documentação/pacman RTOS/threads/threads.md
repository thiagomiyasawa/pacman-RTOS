# Pasta `threading` (threads e concorrência)

Contém as classes que **rodam como tarefas do escalonador** (ou como ISRs) e a infraestrutura que liga as ISRs ao jogo. Tudo é criado por meio das interfaces de [[Ref - Threading e Assets|ports]] (`IThreadAdapter`): nunca se usa `std::thread` diretamente. No PC o adapter simula o escalonador do RTOS; na Black Pill seria o FreeRTOS.

Instanciada por [[main]], que cria `GraphicsThread`, `InputThread` e `GameThread`; as 5 threads de personagem são criadas pelo [[EntityManager]].

## Mapa dos arquivos

| Arquivo | Nota | Tipo | Prioridade | Papel |
|---------|------|------|-----------|-------|
| `GameThread.hpp/.cpp` | [[GameThread]] | Tarefa periódica | `prio::Game` (5) | UI: telas e **produtora de quadros** |
| `GraphicsThread.hpp/.cpp` | [[GraphicsThread]] | Tarefa periódica | `prio::Graphics` (1) | Dona da janela; consome os quadros e desenha |
| `InputThread.hpp/.cpp` | [[InputThread]] | ISRs + thread `HwSim` | `irqprio::*` | Entrada: botões, acelerômetro, sair |
| `ActionQueue.hpp` | [[ActionQueue]] | Estrutura | — | Ponte ISR → jogo (eventos e direção) |
| `Critical.hpp` | [[ActionQueue]] | RAII | — | Seção crítica (interrupções mascaradas) |
| `Priorities.hpp` | [[ActionQueue#Prioridades]] | Constantes | — | Prioridades de tarefas e ISRs |
| `characters/EntityThread.hpp/.cpp` | [[EntityThread]] | Tarefa periódica | — | Base dos personagens: entidade + thread |
| `characters/PlayerThread.hpp/.cpp` | [[PlayerThread]] | Tarefa periódica | `prio::Player` (4) | Jogador |
| `characters/GhostThread.hpp/.cpp` | [[GhostThread]] | Tarefa periódica | `prio::Ghost` (3) | Fantasma genérico |
| `characters/ChaserThread`, `AmbushThread`, `FlankThread`, `ShyThread` | [[GhostThread#Estratégias]] | Tarefa periódica | `prio::Ghost` | As 4 estratégias de alvo |

## Todas as threads do jogo

```
 ISRs (botões, Quit, Accel) ──► ActionQueue ──► GameThread ──► Game::commit ──► StateQueue ──► GraphicsThread
   ▲                              (eventos)        (UI)                                          (desenha)
   │ HwSim (PC): varre teclado     direção ──────────────┐
                                                           ▼
                        PlayerThread ┐              (DesiredDirection)
                        ChaserThread │
                        AmbushThread ├─ EntityThread::cycle ──► mapa compartilhado + SharedEntityState + SharedGameState
                        FlankThread  │
                        ShyThread    ┘
```

| Tarefa | Acorda | Dorme quando |
|--------|--------|--------------|
| `GameThread` | a cada `kFrameMs` (16 ms) jogando, ou `tickMs()` nas telas | nunca dorme indefinidamente neste código; o `wakeUi()` antecipa o ciclo |
| 5 × personagem | a cada período da dificuldade ÷ `speedFactor()` | fora de `Playing`, ciclos de 10 ms ociosos |
| `GraphicsThread` | a cada ciclo (retorna 1 ms) | — |
| `HwSim` | a cada ~2 ms | — |

## Regras de concorrência

1. **Um mutex serializa as regras**: `Game::rules_` é travado pelo ciclo de cada personagem e pelas ações da UI (`handleInput`, `update`, `commit`).
2. **ISR nunca bloqueia nem aloca**: botões só pausam de forma atômica (`Game::pauseIfRunning`) ou enfileiram uma ação; a direção vai para um `DesiredDirection` atômico.
3. **Um único escritor por dado**: cada personagem escreve só no seu `SharedEntityState`; só o `Game` escreve no `SharedGameState` e na `StateQueue`; o mapa é alterado por `SharedMaze` (mutex interno).
4. **Encerramento**: o `Game` sinaliza `shutdown_`/`running_ = false`, os ciclos retornam `0` e `main` faz `join()` de cada thread. O `EntityManager` junta as tarefas dos personagens antes de destruir o resto do `Game`.
5. **Janela SDL**: criada, usada e destruída sempre dentro da `GraphicsThread` (exigência do SDL).

Ver também: [[jogo]], [[Game]], [[EntityManager]].
