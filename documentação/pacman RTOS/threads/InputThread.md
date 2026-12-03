# InputThread (`InputThread.hpp` / `.cpp`)

Entrada do jogo: dona do `InputManager`, registra as ISRs e roda o "hardware" simulado. A entrada **não é tarefa do escalonador**: botões e acelerômetro são **interrupções**.

- **Botões A/B**: o adapter de entrada chama um callback no instante da pressão (como um pino EXTI) que só aciona a linha; o despachante roda a ISR.
- **Acelerômetro e fechar a janela** não têm interrupção própria no PC: a thread `HwSim` varre o teclado e aciona as linhas `Accel` e `Quit`. Na Black Pill essa thread não existe: o hardware dispara as linhas.

```c++
InputThread(Game& game, ActionQueue& actions, SimInterruptAdapter& irq,
            IThreadAdapter& threads, std::unique_ptr<IInputAdapter> adapter);
bool start();
void join();
```

| Método | O que faz |
|--------|-----------|
| Construtor | Só guarda as dependências; nada inicia antes de `start()` |
| `start()` | Inicializa a entrada (`false` se o adapter falhar), registra e habilita as ISRs (`attachIsrs`), liga o callback dos botões e cria a thread `HwSim` (prioridade 0, fora do escalonador) |
| `join()` | Espera a `HwSim` terminar |

## ISRs (`attachIsrs`)

| Linha | Prioridade | Rotina |
|-------|-----------|--------|
| `ButtonA`, `ButtonB` | `irqprio::Button` (3) | `onButton(a)` |
| `Quit` | `irqprio::Quit` (3) | Enfileira `Quit` e `wakeUi()` |
| `Accel` | `irqprio::Accel` (2) | Lê o "registrador" `sensorDir_` e enfileira a direção |

`attach` só associa a rotina e a prioridade; a linha só dispara depois de `enable()`.

`onButton(a)`: se `game.pauseIfRunning()` pausou, termina. Senão enfileira a ação e acorda a UI. Curta e **sem bloquear**.

## `HwSim` (`hardwareLoop`)

Enquanto o jogo roda, a cada ~2 ms (`sleepMs(2)`) varre `input_.poll()`:

| Ação lida | Efeito |
|-----------|--------|
| `ButtonA`/`ButtonB` | Ignorados (chegam por interrupção) |
| `Quit` | `irq_.raise(Irq::Quit)` |
| Inclinação | Guarda em `sensorDir_` e aciona `Irq::Accel` |

Ao sair do laço, finaliza a entrada (`input_.shutdown()`).

Ver também: [[threads]], [[ActionQueue]], [[Game]], [[Screen]].
