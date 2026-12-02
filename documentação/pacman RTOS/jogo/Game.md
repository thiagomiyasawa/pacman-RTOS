# Game (`Game.hpp` / `Game.cpp`)

Orquestrador do jogo. É responsável por:

- a máquina de estados (menu, pronto, jogando, pausa, morte, vitória, fim de jogo);
- as fases, a dificuldade e o sorteio de mapas;
- pontuação, vidas e recorde;
- colisões entre jogador e fantasmas;
- criação das tarefas periódicas das entidades;
- publicar o estado do jogo para as entidades e para a thread gráfica.

O `Game` **não desenha nada**. Ele publica o estado em [[GameState]] (`SharedGameState` e `StateQueue`), e só ele escreve nesses recursos.

## Construção

```c++
Game(std::vector<Maze> mazes, const DesiredDirection* direction,
     IThreadAdapter& threads, IRandomAdapter& random);
```

| Parâmetro | Uso |
|-----------|-----|
| `mazes` | Biblioteca de mapas já validados (pelo menos 1). A cada fase um é sorteado. |
| `direction` | Direção pedida pelo jogador, lida diretamente pelo [[Player]]. |
| `threads` | Sistema de threads (simulado no PC, FreeRTOS na Black Pill). |
| `random` | Fonte de números aleatórios (sorteio de mapa e movimento dos fantasmas assustados). |

O construtor inicia um jogo novo (`newGame`), abre o menu e cria **5 tarefas periódicas** (`Player`, `Chaser`, `Ambush`, `Flank`, `Shy`), cada uma chamando `entityCycle(i)`. O jogador usa a prioridade `prio::Player` e os fantasmas, `prio::Ghost`. As tarefas ficam ociosas até o jogo entrar em `Playing`.

O destrutor sinaliza `shutdown_` e junta as tarefas antes de destruir o restante.

## Máquina de estados

O estado é um `std::atomic<GamePhase>` (`state_`).


| Estado | Duração | O que acontece |
|--------|---------|----------------|
| `Menu` | até o jogador escolher | Menu principal: PLAY, CONTROLS, QUIT |
| `Ready` | 16 passos de UI | Mensagem "pronto" antes de começar |
| `Playing` | até vitória ou morte | Entidades andam; a thread de UI dorme |
| `Paused` | até RESUME | Menu: RESUME, RESTART, MAIN MENU, QUIT |
| `Dying` | 24 passos (`kDeathTicks`) | Animação de morte; depois perde vida ou vai a `GameOver` |
| `Won` | 20 passos | Tela piscando; depois `level_++` e nova fase |
| `GameOver` | até o jogador agir | A volta ao menu, B começa nova partida |

### Concorrência na pausa e nas transições

A ISR dos botões pode pausar o jogo no meio de uma transição feita pela thread do jogo. Por isso:

- `pauseIfRunning()` (contexto de ISR) usa `compare_exchange_strong`: só pausa se o estado ainda for `Playing` ou `Ready`. Não bloqueia nem aloca. Guarda o estado anterior em `stateBeforePause_`, marca `pauseMenuStale_` e acorda a UI.
- `goTo(from, to)` também usa *compare-exchange*: a transição só ocorre se o estado ainda for `from`.
- `applyPendingPause()` zera o menu de pausa na thread do jogo (não na ISR), quando `pauseMenuStale_` está marcado.

## Threads e travas

| Quem | Método | Trava `rules_`? |
|------|--------|-----------------|
| Thread de UI | `handleInput`, `update`, `commit` | Sim |
| Tarefa de cada entidade | `entityCycle` | Sim |
| ISR dos botões | `pauseIfRunning` | Não (só operações atômicas) |

`rules_` é um mutex que serializa tudo que mexe nas regras e nas entidades. A thread de UI é registrada com `setUiThread()` e acordada por `wakeUi()` (seguro de ISR). `requestQuit()` encerra o jogo e acorda a UI.

## Ciclo de uma entidade (`entityCycle`)

Chamado pelo escalonador a cada período da entidade:

1. Se o jogo encerrou, retorna `0` (termina a tarefa). Se o estado não é `Playing`, retorna 10 ms (ociosa).
2. Trava `rules_`.
3. `plan()`: a entidade decide o movimento, lendo o estado publicado, e já altera o mapa compartilhado.
4. `apply()`: executa o movimento (posição, direção e dados de interpolação).
5. `afterStep()`: aplica as regras.
6. `commitLocked()`: publica o novo estado.
7. Retorna o período (em ms, mínimo 1) até a próxima execução.

O período vem de `periodOf(i)`: o período base da [[Utilitarios#Difficulty|dificuldade]] (jogador ou fantasma) dividido por `speedFactor()` da entidade. Um fantasma assustado, por exemplo, tem fator 0,5 e leva o dobro do tempo entre passos.

## Regras após cada passo (`afterStep`)

**Só no passo do jogador:**
- Ponto `.` vale 10; pastilha `o` vale 50 e chama `powerUp()`.
- Incrementa `tick_`.

**Depois de qualquer entidade:**
- `checkCollisions()`.
- Se os pontos acabaram, vai de `Playing` para `Won`.

**Só no passo do jogador, se ainda estiver em `Playing`:**
- Se há fantasmas assustados, o `frightTimer_` conta para baixo; ao chegar a 0, todos deixam de ter medo.
- Caso contrário, `modeTimer_` conta para baixo; ao chegar a 0, alterna entre **dispersão** e **perseguição** e inverte a direção dos fantasmas. A alternância fica **pausada** enquanto há fantasmas assustados.

## Colisões (`checkCollisions`)

Há colisão com um fantasma `collidable()` quando:
- ocupam a **mesma célula**; ou
- **trocaram de posição** no mesmo passo (o que evita atravessar um ao outro).

| Situação | Resultado |
|----------|-----------|
| Fantasma assustado | É comido (`eat()`); pontua em combo: 200, 400, 800, 1600 (`100 << min(combo, 4)`) |
| Fantasma normal | `Playing` → `Dying` (timer de 24 passos) e a UI é acordada |

## Pontuação e combo

- `addScore(pts)` soma e atualiza o recorde (`high_`), que é mantido entre partidas.
- `powerUp()` define `frightTimer_` com `frightTicks` da dificuldade, zera o combo e assusta todos os fantasmas.

## Fases e mapas

- `newGame()`: zera pontos, define 2 vidas e fase 1, e chama `startLevel()`.
- `startLevel()`: calcula a dificuldade (`Difficulty::forLevel`), sorteia o mapa, recria as entidades e as reposiciona.
- `pickMaze()`: sorteia um mapa **diferente do anterior** quando há mais de um, e instala uma cópia limpa em `maze_`.
- `buildEntities()`: cria o jogador e os 4 fantasmas, liga cada um ao mapa compartilhado (`bindMaze`) e ao seu estado visual (`bindView`).
- `resetEntities()`: reposiciona todos, zera medo e combo, volta ao modo dispersão e entra em `Ready`.

### Liberação dos fantasmas

O `Chaser` nasce fora da casa. Os demais saem quando o jogador comeu uma porcentagem dos pontos da fase:

| Fantasma | % base | Local de nascimento |
|----------|--------|---------------------|
| Chaser | 0 | Saída (`X`), já em jogo |
| Ambush | 10 | Marcador `1` |
| Flank | 30 | Marcador `2` |
| Shy | 50 | Marcador `3` |

A porcentagem é multiplicada por `releaseScale` da dificuldade. Quanto maior a fase, menor o valor e mais cedo eles saem.

## Menus

| Tela | Botão A | Botão B |
|------|---------|---------|
| Menu principal | Avança a seleção | Confirma: PLAY, CONTROLS ou QUIT |
| Controles | Volta | Volta |
| Pausa | Avança a seleção | Confirma: RESUME, RESTART, MAIN MENU ou QUIT |
| Em jogo (`Playing`/`Ready`) | Pausa | Nada |
| Fim de jogo | Volta ao menu | Nova partida |

A ação `Quit` encerra o jogo em qualquer tela. A inclinação **não** passa pelo `Game`: o [[Player]] a lê direto de `DesiredDirection`.

## Janela e desenho

- Constantes de layout (pixels): `CELL = 20`, `HUD_TOP = 48`, `HUD_BOTTOM = 32`, janela mínima 560x700.
- `windowWidth()` e `windowHeight()` cabem no **maior** mapa da biblioteca; mapas menores ficam centralizados.
- `buildState()` monta a instantânea: no menu, só os dados do menu; na partida, quadro, HUD, posições, efeitos (tela piscando na vitória, pastilhas piscando) e menu de pausa. As posições do jogador e do `Chaser` vão no estado porque os fantasmas as usam para escolher alvos.

## Acesso para outras partes

| Método | Retorno |
|--------|---------|
| `frames()` | Fila de quadros consumida pela thread gráfica |
| `entityViews()` | Um `IDrawable` por entidade (0 = jogador, 1..4 = fantasmas) |
| `map()` | Provedor do mapa em jogo (`IMapProvider`) |
| `sharedState()` | Estado compartilhado, somente leitura |
| `isRunning()` / `playing()` | Se o jogo segue ativo / se está em `Playing` |
| `tickMs()` | Duração do passo lógico da dificuldade atual |

Ver também: [[jogo]], [[Entity]], [[Ghost]], [[Player]], [[Maze]], [[SharedMaze]], [[GameState]], [[Utilitarios]].
