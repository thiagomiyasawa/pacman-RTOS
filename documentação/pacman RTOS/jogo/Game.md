# Game (`Game.hpp` / `Game.cpp`)

Orquestrador do jogo. É responsável por:

- a máquina de estados (menu, pronto, jogando, pausa, morte, vitória, fim de jogo);
- pontuação, vidas, recorde, combo e os temporizadores de medo e de modo (dispersão/perseguição);
- aplicar as consequências das colisões (pontos, morte);
- publicar o estado do jogo para as entidades e para a thread gráfica.

O resto foi delegado a três classes-membro:

| Membro | Nota | Papel |
|--------|------|-------|
| `screen_` | [[Screen]] | Tela atual, menus, temporizador de telas e pausa pela ISR |
| `level_` | [[Level]] | Biblioteca de mapas, mapa em jogo, número da fase e dificuldade |
| `entities_` | [[EntityManager]] | Jogador e fantasmas (entidade + thread): criação, configuração, colisões |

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

O construtor cria o `Level` e o `EntityManager` (que cria as **5 threads de personagem**: `PlayerThread`, `ChaserThread`, `AmbushThread`, `FlankThread`, `ShyThread`), inicia um jogo novo (`newGame`), abre o menu (`screen_.openMenu()`) e só então inicia as tarefas (`entities_.start`), quando tudo já está construído e configurado. O jogador usa a prioridade `prio::Player` e os fantasmas, `prio::Ghost`. As tarefas ficam ociosas até o jogo entrar em `Playing`.

O destrutor sinaliza `shutdown_` e junta as tarefas (`entities_.join()`) antes de destruir o restante.

## Máquina de estados

A tela atual é um `std::atomic<GamePhase>` guardado na [[Screen]] (`screen_.phase()`).


| Estado | Duração | O que acontece |
|--------|---------|----------------|
| `Menu` | até o jogador escolher | Menu principal: PLAY, CONTROLS, QUIT |
| `Ready` | 16 passos de UI | Mensagem "pronto" antes de começar |
| `Playing` | até vitória ou morte | Entidades andam; a thread de UI dorme |
| `Paused` | até RESUME | Menu: RESUME, RESTART, MAIN MENU, QUIT |
| `Dying` | 24 passos (`kDeathTicks`) | Animação de morte; depois perde vida ou vai a `GameOver` |
| `Won` | 20 passos | Tela piscando; depois `startLevel(level_.number() + 1)` |
| `GameOver` | até o jogador agir | A volta ao menu, B começa nova partida |

### Concorrência na pausa e nas transições

A ISR dos botões pode pausar o jogo no meio de uma transição feita pela thread do jogo. Por isso:

Essa lógica mora na [[Screen]]:

- `Game::pauseIfRunning()` (contexto de ISR) chama `screen_.pauseIfRunning()`, que usa `compare_exchange_strong`: só pausa se a tela ainda for `Playing` ou `Ready`. Não bloqueia nem aloca. Guarda a tela anterior em `phaseBeforePause_` e marca `pauseMenuStale_`; o `Game` então acorda a UI.
- `screen_.goTo(from, to)` também usa *compare-exchange*: a transição só ocorre se a tela ainda for `from`.
- `screen_.applyPendingPause()` zera o menu de pausa na thread do jogo (não na ISR), quando `pauseMenuStale_` está marcado. O `Game` o chama em `handleInput`, `update`, `commit` e `commitLocked`.

## Threads e travas

| Quem | Método | Trava `rules_`? |
|------|--------|-----------------|
| Thread de UI | `handleInput`, `update`, `commit` | Sim |
| Tarefa de cada entidade | `EntityThread::cycle` | Sim |
| ISR dos botões | `pauseIfRunning` | Não (só operações atômicas) |

`rules_` é um mutex que serializa tudo que mexe nas regras e nas entidades. A thread de UI é registrada com `setUiThread()` e acordada por `wakeUi()` (seguro de ISR). `requestQuit()` encerra o jogo e acorda a UI.

## Ciclo de uma entidade (`EntityThread::cycle`)

Cada personagem é uma classe-thread (`threading/characters`, `friend` do `Game`). O escalonador chama `cycle()` a cada período da entidade:

1. Se o jogo encerrou (`shutdown_` ou `!running_`), retorna `0` (termina a tarefa). Se a tela não é `Playing`, retorna 10 ms (ociosa).
2. Trava `rules_`.
3. `plan()`: a entidade decide o movimento, lendo o estado publicado, e já altera o mapa compartilhado.
4. `apply()`: executa o movimento (posição, direção e dados de interpolação).
5. `afterMove(m)`: regras próprias do personagem (o jogador pontua).
6. `Game::checkCollisions()`.
7. Se ainda em `Playing`: `afterCollisions()` (temporizadores do jogador) e, se os pontos acabaram, `screen_.goTo(Playing, Won)` com timer de 20 passos e `wakeUi()`.
8. `commitLocked()`: publica o novo estado em `shared_` (o quadro é postado por `commit()`, na thread de UI).
9. Retorna o período (em ms, mínimo 1) até a próxima execução.

O período vem de `entities_.periodOf(i, level_.difficulty())`: o período base da [[Utilitarios#Difficulty|dificuldade]] (jogador ou fantasma) dividido por `speedFactor()` da entidade. Um fantasma assustado, por exemplo, tem fator 0,5 e leva o dobro do tempo entre passos.

## Regras após cada passo

**Só no passo do jogador (`PlayerThread::afterMove`):**
- Ponto `.` vale 10; pastilha `o` vale 50 e chama `powerUp()`.
- Incrementa `tick_`.

**Depois de qualquer entidade:**
- `checkCollisions()` e, se os pontos acabaram, `Playing` → `Won`.

**Só no passo do jogador, se ainda estiver em `Playing` (`PlayerThread::afterCollisions`):**
- Se há fantasmas assustados, o `frightTimer_` conta para baixo; ao chegar a 0, `entities_.clearFright()`.
- Caso contrário, `modeTimer_` conta para baixo; ao chegar a 0, alterna entre **dispersão** e **perseguição** (`scatter_`), reinicia o timer com `scatterTicks`/`chaseTicks` de `level_.difficulty()` e chama `entities_.reverseGhosts()`. A alternância fica **pausada** enquanto há fantasmas assustados.

## Colisões (`checkCollisions`)

A detecção está no [[EntityManager]] (`checkCollisions(eaten)`): colisão com um fantasma `collidable()` quando ocupam a **mesma célula** ou **trocaram de posição** no mesmo passo. O `Game` aplica as consequências:

| Situação | Resultado |
|----------|-----------|
| Fantasma assustado | É comido (`eat()`); cada um incrementa `combo_` e pontua 200, 400, 800, 1600 (`100 << min(combo, 4)`) |
| Fantasma normal | `Playing` → `Dying` (timer de 24 passos) e a UI é acordada |

## Pontuação e combo

- `addScore(pts)` soma e atualiza o recorde (`high_`), que é mantido entre partidas.
- `powerUp()` define `frightTimer_` com `frightTicks` da dificuldade, zera o combo e chama `entities_.frighten()`.

## Fases e mapas

- `newGame()`: zera pontos, define 2 vidas e fase 1, e chama `startLevel()`.
- `startLevel(n)`: `level_.start(n)` (dificuldade + mapa sorteado, ver [[Level]]), `entities_.configure(level_)` (posições e liberação) e `resetEntities()`. Os personagens são os mesmos a cada fase; só são reconfigurados.
- `resetEntities()`: `entities_.reset(...)` reposiciona todos; zera medo e combo, volta ao modo dispersão e entra em `Ready` (timer de 16 passos).

### Liberação dos fantasmas

O `Chaser` nasce fora da casa. Os demais saem quando o jogador comeu uma porcentagem dos pontos da fase:

| Fantasma | % base | Local de nascimento |
|----------|--------|---------------------|
| Chaser | 0 | Saída (`X`), já em jogo |
| Ambush | 10 | Marcador `1` |
| Flank | 30 | Marcador `2` |
| Shy | 50 | Marcador `3` |

A configuração é feita pelo [[EntityManager]] (`configure`). A porcentagem é multiplicada por `releaseScale` da dificuldade (`Level::releasePct`). Quanto maior a fase, menor o valor e mais cedo eles saem.

## Menus

| Tela | Botão A | Botão B |
|------|---------|---------|
| Menu principal | Avança a seleção | Confirma: PLAY, CONTROLS ou QUIT |
| Controles | Volta | Volta |
| Pausa | Avança a seleção | Confirma: RESUME, RESTART, MAIN MENU ou QUIT |
| Em jogo (`Playing`/`Ready`) | Pausa | Nada |
| Fim de jogo | Volta ao menu | Nova partida |

A lógica de menus e pausa está na [[Screen]], que devolve um `ScreenAction` (`NewGame`, `Quit`) ao `Game` (`apply`). A ação `Quit` encerra o jogo em qualquer tela. A inclinação **não** passa pelo `Game`: o [[Player]] a lê direto de `DesiredDirection`.

## Janela e desenho

- Constantes de layout (pixels): `CELL = 20`, `HUD_TOP = 48`, `HUD_BOTTOM = 32`, janela mínima 560x700.
- `windowWidth()` e `windowHeight()` cabem no **maior** mapa da biblioteca; mapas menores ficam centralizados.
- `windowWidth()`/`windowHeight()` e as constantes vêm do [[Level]].
- `buildState()` monta a instantânea: no menu, só os dados do menu; na partida, quadro, HUD, posições, efeitos (tela piscando na vitória, pastilhas piscando) e menu de pausa. As posições do jogador e do `Chaser` (`entities_.playerPos()`/`chaserPos()`) vão no estado porque os fantasmas as usam para escolher alvos.

## Acesso para outras partes

| Método | Retorno |
|--------|---------|
| `frames()` | Fila de quadros consumida pela thread gráfica. Cada quadro já leva a cópia do mapa e o `DrawInfo` de cada entidade (`commit()`) |
| `threads()` | Adapter de threads em uso |
| `sharedState()` | Estado compartilhado, somente leitura |
| `isRunning()` / `playing()` | Se o jogo segue ativo / se está em `Playing` |
| `tickMs()` | Duração do passo lógico da dificuldade atual |

Ver também: [[jogo]], [[Screen]], [[Level]], [[EntityManager]], [[Entity]], [[Ghost]], [[Player]], [[Maze]], [[SharedMaze]], [[GameState]], [[Utilitarios]].
