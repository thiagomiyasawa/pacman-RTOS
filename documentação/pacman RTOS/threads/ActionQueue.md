# ActionQueue, CriticalSection e Prioridades

Infraestrutura de concorrência da pasta `threading`: `ActionQueue.hpp`, `Critical.hpp` e `Priorities.hpp`.

## ActionQueue (`ActionQueue.hpp`)

Ponte entre as ISRs e o jogo.

- **Eventos** (botões, Quit) vão para uma fila protegida por seção crítica (a ISR não bloqueia).
- A **direção** (inclinação) vai para um `DesiredDirection` atômico lido direto pelo [[PlayerThread]]: só o valor mais recente importa.

| Método | Quem chama | O que faz |
|--------|-----------|-----------|
| `ActionQueue(irq)` | `main` | Guarda o adapter de interrupções usado nas seções críticas |
| `push(actions)` | ISRs | Direções atualizam a direção desejada; as demais ações viram eventos enfileirados dentro de uma seção crítica |
| `drainEvents()` | [[GameThread]] | Retira todos os eventos pendentes (do mais antigo ao mais novo), esvaziando a fila, dentro de seção crítica |
| `direction()` | `main` | Referência à direção desejada, entregue ao `PlayerThread` |

## CriticalSection (`Critical.hpp`)

Guarda RAII: as interrupções ficam mascaradas enquanto o objeto viver. Para dados compartilhados com ISRs.

| Método | O que faz |
|--------|-----------|
| `CriticalSection(irq)` | Entra na seção crítica (`enterCritical`) |
| `~CriticalSection()` | Sai (`exitCritical`) |
| cópia / atribuição | Proibidas |

## Prioridades

Constantes em `Priorities.hpp` (maior = mais urgente). Tarefas e ISRs são espaços independentes: uma ISR sempre preempta qualquer tarefa.

| Espaço | Constante | Valor | Uso |
|--------|-----------|-------|-----|
| `pac::prio` (tarefas) | `Game` | 5 | UI: menus, pausa, fim de jogo; produtora de quadros ([[GameThread]]) |
| | `Player` | 4 | [[PlayerThread]] |
| | `Ghost` | 3 | Os 4 fantasmas (empate: revezam) |
| | `Graphics` | 1 | [[GraphicsThread]], segundo plano |
| | `Isr` | 10 | Thread "NVIC" da simulação de interrupções |
| `pac::irqprio` (ISRs) | `Timer` | 4 | Tick do jogo: não pode atrasar |
| | `Quit`, `Button` | 3 | Encerramento e botões A/B |
| | `Accel` | 2 | Acelerômetro (o dado mais recente vale) |

Ver também: [[threads]], [[InputThread]].
