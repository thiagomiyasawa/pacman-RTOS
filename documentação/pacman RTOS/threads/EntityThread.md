# EntityThread (`characters/EntityThread.hpp` / `.cpp`)

Base abstrata dos personagens. Cada personagem (jogador e 4 fantasmas) é **uma classe** que junta duas coisas:

- a **entidade** do labirinto: posição, direção, célula anterior e dados de interpolação;
- a **tarefa periódica** que a move.

Guarda o estado, **publica** o estado visual no próprio [[GameState|SharedEntityState]] (só ela escreve) e, a cada período, decide e executa um passo (uma célula). O que é específico de cada personagem fica nas derivadas ([[PlayerThread]], [[GhostThread]]).

Criada pelo [[EntityManager]]; o `Game` é `friend` das classes de thread para que o ciclo use `rules_`, `shared_`, `screen_`, `level_` e `entities_`.

## Construção e ciclo de vida

```c++
EntityThread(Game& game, std::size_t index, const ThreadSpec& spec); // protegido
```

| Método | O que faz |
|--------|-----------|
| `start(threads)` | Cria a tarefa periódica (`createPeriodicThread`), ociosa até o jogo rodar. Só chamar com o personagem **totalmente construído e configurado** |
| `join()` | Espera a tarefa terminar (o `Game` já sinalizou o encerramento). O destrutor **não** junta: chame `join()` antes de destruir |
| `bindMaze(maze)` | Liga ao `SharedMaze` compartilhado (não é dono) |
| `bindView(view)` | Liga ao seu `SharedEntityState` (não é dono) e publica na hora |
| `reset()` *(virtual)* | Volta à posição/direção iniciais (`setStart`) e publica |
| `setStart(sx, sy, sdx, sdy)` *(protegido)* | Define a posição/direção iniciais usadas por `reset()` (muda a cada fase) |

## Ciclo da tarefa (`cycle`)

O escalonador chama a cada período. **O tempo entre execuções define a velocidade**; cada execução anda exatamente 1 célula.

1. Se `shutdown_` ou `!running_`: retorna `0` (encerra a tarefa).
2. Trava `rules_`. Se a tela não é `Playing`: retorna 10 ms (ociosa).
3. Calcula `periodMs = entities_.periodOf(index, difficulty)`.
4. `plan(world)` decide o movimento lendo o estado publicado (`shared_.read()`); já pode alterar o mapa.
5. `apply(move, nowUs, periodMs)` executa o passo e publica.
6. `afterMove(move)` (gancho): regras próprias (jogador pontua).
7. `Game::checkCollisions()`.
8. Se ainda em `Playing`: `afterCollisions()` (gancho) e, se acabaram os pontos, `Playing` → `Won` (timer de 20 passos, `wakeUi()`).
9. `Game::commitLocked()` publica o estado e retorna o período em ms (mínimo 1).

## Pontos de extensão (derivadas)

| Método | Obrigatório | Uso |
|--------|-------------|-----|
| `plan(world)` *(virtual pura)* | Sim | Decide o próximo `Move` (`Move{}` = parado). `World` = `GameState` (somente leitura); o mapa vem de `maze_` |
| `describe(info)` *(virtual pura)* | Sim | Define `kind`/`id` do sprite no `DrawInfo` |
| `apply(move, nowUs, periodMs)` | Não | Padrão: `beginStep`, aplica nova direção, anda a célula e guarda origem, instante e duração (interpolação) |
| `afterMove(m)` | Não | Logo após o movimento, antes das colisões |
| `afterCollisions()` | Não | Depois das colisões, se ainda `Playing` |
| `speedFactor()` | Não | Multiplicador do período (1 normal; 0,5 = o dobro do tempo) |

## Auxiliares protegidos

| Método | Para que serve |
|--------|----------------|
| `publish()` | Escreve o `DrawInfo` no `SharedEntityState`; chamar sempre que algo visível mudar |
| `beginStep()` | Guarda a célula atual como anterior (`px_`, `py_`) |
| `moveDir(dirIndex, mazeWidth)` | Anda uma célula localmente (wrap no túnel), sem consultar o mapa |
| `stepInMaze(dirIndex, door, avoidGhosts)` | Anda uma célula **alterando o mapa compartilhado** (`moveEntity`). `false` = bloqueado (o mapa não muda) |
| `game()` | Referência ao `Game` |

## Consultas

`index()` (0 = jogador; também o id na ocupação do [[Maze]]), `x()`, `y()`, `prevX()`, `prevY()` (usadas em colisões por troca), `dx()`, `dy()`, `pos()`.

## Interpolação

`moveStartUs_`, `periodUs_`, `ox_/oy_` (origem do último movimento) vão no `DrawInfo`: a thread gráfica interpola a posição entre a célula de origem e a atual durante `periodUs_`. Em `reset()`, `periodUs_ = 1` significa "movimento já terminado": desenha parado.

Ver também: [[threads]], [[EntityManager]], [[Entity]], [[Game]].
