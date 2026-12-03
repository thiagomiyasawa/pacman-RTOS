# GameThread (`GameThread.hpp` / `.cpp`)

Tarefa periódica da **UI**, prioridade `prio::Game` (5). Gerencia as telas (menu, pausa, pronto, morte, vitória, fim de jogo) e é a **produtora de quadros**: a cada ciclo coleta o que a tela precisa e posta o quadro na fila que a [[GraphicsThread]] consome. Quem faz o jogo andar são as tarefas dos personagens ([[EntityThread]]).

```c++
GameThread(Game& game, ActionQueue& actions, IThreadAdapter& threads);
void join();
```

O construtor cria a tarefa (`"Game"`) e a registra no jogo com `game.setUiThread(...)`, para que ISRs e personagens possam acordá-la com `wakeUi()`. `game` e `actions` devem viver mais que a thread. O `thread_` é o último membro: a tarefa só começa com o resto já construído.

## Ciclo (`cycle`)

1. Se `!game.isRunning()`: retorna `0` (encerra).
2. Drena `actions.drainEvents()` e chama `game.handleInput(a)` para cada ação enfileirada pelas ISRs.
3. Se `!game.playing()`: `game.update()` (avança as telas no passo lógico). Jogando, quem anda são os personagens.
4. `game.commit()`: monta o estado, **posta o quadro** em `frames()`.
5. Retorna o tempo até o próximo ciclo:
   - jogando: `kFrameMs = 16` ms (taxa de quadros);
   - nas telas (menu, pausa, pronto, morte...): `game.tickMs()`, o passo lógico delas;
   - `0` se o jogo encerrou.

Ver também: [[threads]], [[Game]], [[Screen]], [[ActionQueue]], [[GraphicsThread]].
