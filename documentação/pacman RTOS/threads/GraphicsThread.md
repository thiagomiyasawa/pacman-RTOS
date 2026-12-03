# GraphicsThread (`GraphicsThread.hpp` / `.cpp`)

Tarefa periódica de **desenho**, prioridade `prio::Graphics` (1, segundo plano). É dona do `GraphicsManager` e da janela: o SDL exige criar, usar e destruir a janela **sempre na mesma thread**, então tudo acontece nos ciclos desta tarefa.

```c++
using AdapterFactory = std::function<std::unique_ptr<IGraphicsAdapter>()>;
GraphicsThread(Game& game, IThreadAdapter& threads, AdapterFactory makeAdapter, std::string title);
bool waitReady();
void join();
```

| Método | O que faz |
|--------|-----------|
| Construtor | Cria a tarefa (`"Graphics"`) e um semáforo `ready_`. `makeAdapter` é a fábrica do adapter gráfico (escolhida no `main`, **chamada dentro da thread**) |
| `waitReady()` | Bloqueia no semáforo até a inicialização terminar. `true` se o gráfico iniciou, `false` se falhou. O `main` espera por aqui |
| `join()` | Espera a tarefa terminar |

## Ciclo (`cycle`)

1. **Primeiro ciclo** (`gfx_` vazio): cria o `GraphicsManager`, `init(title, game.windowWidth(), game.windowHeight())`, `loadSprites()` e `attachFrames(&game.frames())`. Libera `ready_` (`give`). Em caso de falha, libera também e retorna `0`. Retorna `1`.
2. Se o jogo terminou: `shutdown()`, destrói o gerenciador e retorna `0`.
3. Senão: `pumpEvents()` + `render()` e retorna `1` (ms).

O mapa e as entidades **não** são ligados aqui: cada quadro (`GameState`) já traz a cópia do mapa e o `DrawInfo` de cada entidade, postados pela [[GameThread]].

Ver também: [[threads]], [[GameThread]], [[GameState]], [[Game]].
