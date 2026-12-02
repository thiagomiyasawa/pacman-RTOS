# Referência: pasta `game`

Voltar: [[Referência de funções]]. Visão geral da pasta: [[jogo]].

## Game (`Game.hpp` / `Game.cpp`)

Orquestrador: máquina de estados, regras, pontuação, colisões, fases. Detalhes de concorrência em [[Game]].

### Públicas

| Função | Para que serve |
|--------|----------------|
| `Game(mazes, direction, threads, random)` | Cria um jogo novo, abre o menu e cria **uma tarefa periódica por entidade** (jogador + 4 fantasmas), cada uma chamando `entityCycle(i)`. |
| `~Game()` | Sinaliza o encerramento (`shutdown_`) e junta as tarefas das entidades antes de destruir o resto. |
| `windowWidth()` | Largura da janela: cabe no maior mapa da biblioteca (mínimo `MIN_WINDOW_W`). |
| `windowHeight()` | Altura da janela: maior mapa + HUDs (mínimo `MIN_WINDOW_H`). |
| `handleInput(action)` | Trata botões/Quit conforme a tela atual (menu, pausa, jogo, fim de jogo). Thread de UI; trava `rules_`. A inclinação **não** passa por aqui: o jogador lê `DesiredDirection` direto. |
| `update()` | Avança um passo das telas (Ready → Playing, Dying → reinício/GameOver, Won → próxima fase, tick do menu). Com o jogo rodando não faz nada. |
| `commit()` | Versão pública de `commitLocked()`: trava `rules_` e publica o estado. Chamada pela thread de UI. |
| `frames()` | Devolve a fila de quadros (`StateQueue`) consumida pela thread gráfica. |
| `entityViews()` | Devolve um `IDrawable` por entidade (0 = jogador, 1..4 = fantasmas) para o `GraphicsManager`. |
| `threads()` | Devolve o adapter de threads em uso. |
| `map()` | Devolve o mapa como `IMapProvider` (o gráfico pede `snapshot()` por aqui). |
| `pauseIfRunning()` | **Contexto de ISR.** Se estiver em Ready/Playing, muda para Paused de forma atômica e acorda a UI. Retorna `true` se pausou. |
| `sharedState()` | Acesso somente leitura ao `SharedGameState`. |
| `isRunning()` | `false` depois que o jogo pediu para encerrar. |
| `requestQuit()` | Pede o encerramento e acorda a thread de UI. |
| `playing()` | `true` se o estado é Playing (a thread de UI pode dormir). |
| `setUiThread(t)` | Registra a thread de UI que será acordada por `wakeUi()`. |
| `wakeUi()` | Acorda a thread de UI (seguro de ISR). |
| `tickMs()` | Duração do passo lógico da dificuldade atual, em ms. |

### Privadas

| Função | Para que serve |
|--------|----------------|
| `handleMenuInput(a)` | Menu principal: A avança a seleção, B confirma (PLAY / CONTROLS / QUIT); tela de controles volta com qualquer botão. |
| `handlePauseInput(a)` | Menu de pausa: A avança, B executa RESUME / RESTART / MAIN MENU / QUIT. |
| `openMenu()` | Reinicia o menu principal e muda o estado para Menu. |
| `openPause()` | Reinicia o menu de pausa, guarda Ready/Playing e muda para Paused. |
| `applyPendingPause()` | Se a ISR pausou, zera o menu de pausa (feito na thread do jogo, nunca na ISR). |
| `goTo(from, to)` | Transição atômica de estado (`compare_exchange`): só ocorre se o estado ainda for `from`. Protege contra a ISR de pausa. |
| `newGame()` | Zera pontos, vidas e fase e inicia a fase 1 (o recorde é mantido). |
| `startLevel()` | Aplica a dificuldade da fase, sorteia o mapa e recria/reposiciona as entidades. |
| `pickMaze()` | Sorteia um mapa da biblioteca (evita repetir o anterior) e o instala em `maze_`. |
| `buildEntities()` | Recria jogador e fantasmas nas posições do mapa, define a % de liberação de cada fantasma e liga cada um ao mapa (`bindMaze`) e ao seu estado visual (`bindView`). |
| `resetEntities()` | Reposiciona todas as entidades, zera medo/combo, volta ao modo dispersão e entra em Ready. |
| `checkCollisions()` | Colisão = mesma célula ou troca de posição. Fantasma assustado é comido (200/400/800/1600); senão o jogador morre (Playing → Dying). |
| `addScore(pts)` | Soma pontos e atualiza o recorde. |
| `powerUp()` | Pastilha de poder: inicia o tempo de medo, zera o combo e assusta todos os fantasmas. |
| `entityCycle(i)` | **Ciclo da tarefa da entidade i**: `plan()` → `apply()` → `afterStep()` → `commitLocked()`. Retorna os ms até o próximo ciclo (o período define a velocidade). |
| `afterStep(i, m)` | Regras após o passo: pontua e conta o tempo (só jogador), alterna dispersão/perseguição, trata o fim do medo, colisões e vitória. |
| `commitLocked()` | Constrói o estado, grava em `shared_` e posta em `frames_`. Exige `rules_` travado. |
| `periodOf(i)` | Período da entidade i em ms = período base da dificuldade ÷ `speedFactor()`. |
| `buildState()` | Monta a instantânea imutável (`GameState`): menu, ou quadro + HUD + posições + efeitos + menu de pausa. |
| `makeViews(threads)` *(static)* | Cria um `SharedEntityState` por entidade. |

---

## Entity (`Entity.hpp` / `Entity.cpp`)

Classe base abstrata de tudo que se move. Ver [[Entity]].

| Função | Para que serve |
|--------|----------------|
| `~Entity()` | Destrutor virtual (destruir subclasses via ponteiro base). |
| `reset()` *(virtual)* | Volta à posição/direção iniciais e publica o estado visual. |
| `plan(world)` *(virtual pura)* | **Decide** o próximo movimento lendo o estado publicado; devolve um `Move` (`Move{}` = parado). |
| `apply(move, nowUs, periodMs)` *(virtual)* | **Executa** o movimento decidido e guarda os dados de interpolação (instante e duração). |
| `bindMaze(maze, id)` | Liga a entidade ao `SharedMaze` e define seu id na camada de ocupação. |
| `bindView(view)` | Liga ao seu `SharedEntityState` e publica o estado atual. |
| `speedFactor()` *(virtual)* | Multiplicador de velocidade (1 = normal; 0,5 = o dobro do tempo entre execuções). |
| `x()`, `y()` | Célula atual. |
| `prevX()`, `prevY()` | Célula anterior (usada em colisões por troca de posição). |
| `dx()`, `dy()` | Direção atual (-1, 0 ou 1). |
| `pos()` | Posição + direção juntas (`Pos`). |
| `Entity(startX, startY, startDx, startDy)` *(protected)* | Guarda posição/direção iniciais usadas por `reset()`. |
| `describe(info)` *(protected, virtual pura)* | Subclasse define o tipo de sprite no `DrawInfo`. |
| `publish()` *(protected)* | Escreve o estado visual no `SharedEntityState`. Chamar sempre que algo visível mudar. |
| `beginStep()` *(protected)* | Guarda a célula atual como anterior. |
| `moveDir(dirIndex, mazeWidth)` *(protected)* | Anda uma célula na direção (com wrap no túnel), sem consultar o mapa. |
| `stepInMaze(dirIndex, door, avoidGhosts)` *(protected)* | Anda uma célula **alterando o mapa compartilhado**. `false` = bloqueado (mapa não muda). |
| `makeDrawInfo()` *(private)* | Monta o `DrawInfo` com posição, direção e dados de movimento. |

## Player (`Player.hpp` / `Player.cpp`)

| Função | Para que serve |
|--------|----------------|
| `Player(startX, startY, input)` | Cria o jogador virado para a esquerda; `input` é de onde lê a direção pedida. |
| `plan(world)` | Vira se a direção desejada estiver livre, anda no mapa compartilhado e consome o que houver no destino (`Move.ate`). |
| `describe(info)` *(protected)* | Define o sprite como jogador. |

## Ghost (`Ghost.hpp` / `Ghost.cpp`)

Fantasma genérico (modos `House`, `Leave`, `Normal`, `Eaten` + assustado). Subclasses só definem a estratégia de alvo. Ver [[Ghost]].

| Função | Para que serve |
|--------|----------------|
| `reset()` | Volta ao estado inicial (modo, medo, bloqueio, solidez no mapa) e publica. |
| `plan(world)` | Decide conforme o modo: esperar liberação, sair da casa, voltar para casa ou perseguir/dispersar; tenta andar no mapa. |
| `apply(move, nowUs, periodMs)` | Executa o movimento e aplica o evento de mudança de modo (liberar, entrar em Normal/Leave). |
| `speedFactor()` | 0,5 se assustado em modo Normal; senão 1,0. |
| `frighten()` | Assusta o fantasma (só em Normal/Leave) e inverte a direção. |
| `clearFright()` | Encerra o medo e republica o estado visual. |
| `eat()` | Foi comido: vira olhos (`Eaten`), deixa de estar assustado e de ser sólido no mapa. |
| `reverse()` | Inverte a direção (troca dispersão/perseguição); só vale em Normal. |
| `mode()` | Modo atual. |
| `frightened()` | `true` se está assustado. |
| `collidable()` | `true` se pode colidir com o jogador (Normal ou Leave). |
| `Ghost(spriteId, x, y, releasePct, startsOutside, random)` *(protected)* | Construtor das subclasses; cria o gerador aleatório próprio do fantasma. |
| `describe(info)` *(protected)* | Sprite: olhos se comido, assustado se com medo, senão o fantasma normal. |
| `chaseTarget(world, tx, ty)` *(protected, virtual pura)* | Estratégia: célula-alvo no modo perseguição. |
| `scatterTarget(w, tx, ty)` *(protected, virtual pura)* | Estratégia: célula-alvo (canto) no modo dispersão. |
| `chooseNormalDir(world)` *(private)* | Em Normal, escolhe a direção (sem inverter) que chega mais perto do alvo, ou aleatória se assustado; `-1` = parado. |

### Estratégias

| Classe | Sprite | `chaseTarget` | `scatterTarget` |
|--------|--------|---------------|-----------------|
| `ChaserGhost` | 0 | A própria célula do jogador | Canto superior direito |
| `AmbushGhost` | 1 | 4 células à frente do jogador | Canto superior esquerdo |
| `FlankGhost` | 2 | Reflexo do perseguidor em torno do ponto 2 células à frente do jogador | Canto inferior direito |
| `ShyGhost` | 3 | O jogador se estiver longe (> 8 células); senão o canto de dispersão | Canto inferior esquerdo |

Cada uma tem apenas o construtor `(x, y, releasePct, outside, random)`, que repassa o sprite fixo para `Ghost`.

---

## Maze (`Maze.hpp` / `Maze.cpp`)

Grade de tiles, ocupação por personagens, regras de passagem e busca de caminho. Implementa `ITileSource`. Formato do mapa e validação em [[Maze]].

| Função | Para que serve |
|--------|----------------|
| `loadFromFile(path, error)` | Lê o arquivo e delega a `loadFromText`. |
| `loadFromText(text, error)` | Interpreta e valida o mapa (P, X, 1/2/3 exatamente uma vez; linhas do mesmo tamanho). `false` + mensagem se inválido. |
| `reset()` | Restaura pontos e pastilhas, zera a ocupação e recalcula contadores. |
| `width()`, `height()` | Dimensões da grade em células. |
| `playerStart()` | Célula inicial do jogador (`P`). |
| `ghostSpawn(i)` | Célula de nascimento do fantasma i (0 = saída `X`; 1..3 = casa). |
| `ghostExit()` | Saída da casa (`X`). |
| `ghostHome()` | Célula `1`: ponto de retorno dos fantasmas comidos. |
| `passable(x, y, door)` | Se a célula pode ser ocupada (x faz wrap no túnel; y fora = `false`; porta só com permissão). |
| `bfsDir(sx, sy, tx, ty)` | Busca em largura: direção (0..3) do primeiro passo do caminho mínimo; `-1` se chegou ou não há caminho. |
| `consume(x, y)` | Come o ponto/pastilha da célula; devolve `'.'`, `'o'` ou `0`. |
| `dotsLeft()` | Pontos/pastilhas restantes. |
| `collectedPercent()` | % (0..100) já comida na fase. Base da liberação dos fantasmas. |
| `clearEntities()` | Remove todos os personagens da camada de ocupação. |
| `place(id, x, y)` | Coloca o personagem (id 0..7) na célula. |
| `moveEntity(id, fx, fy, tx, ty, door, avoidGhosts)` | Move o personagem se o destino for passável; com `avoidGhosts` recusa célula com outro fantasma. |
| `ghostAt(x, y, exceptId)` | Há fantasma **sólido** de outro id na célula? |
| `setGhostSolid(id, solid)` | `false` = etéreo (olhos voltando): não bloqueia nem é bloqueado. |
| `occupants(x, y)` | Bitmask dos personagens na célula. |
| `tileWidth()`, `tileHeight()`, `tile(x, y)` | Implementação de `ITileSource` para o gráfico. |
| `idx(x, y)` *(private)* | Índice linear em `occ_` (x com wrap). |

## SharedMaze (`SharedMaze.hpp`)

Envoltório thread-safe de `Maze`: cada método trava o mutex e delega ao método de mesmo nome (mesma semântica). Ver [[SharedMaze]].

| Função | Para que serve |
|--------|----------------|
| `SharedMaze(threads)` | Cria o mutex pelo adapter de threads. |
| `load(m)` | Instala um mapa novo (início de fase). |
| `consume`, `clearEntities`, `place`, `moveEntity`, `setGhostSolid` | **Escrita** atômica no mapa (ver `Maze`). |
| `ghostAt`, `passable`, `bfsDir` | **Leitura** atômica (ver `Maze`). |
| `width`, `height`, `collectedPercent`, `dotsLeft`, `playerStart`, `ghostSpawn`, `ghostExit`, `ghostHome` | Leituras de dados do mapa, via `read()`. |
| `snapshot()` | `IMapProvider`: cópia consistente e imutável do mapa, pedida pela thread gráfica a cada quadro. |
| `read(f)` *(private)* | Executa `f(maze)` com o mutex travado. |

## SharedEntityState (`SharedEntityState.hpp`)

Estado visual de **uma** entidade, protegido por mutex. Escreve só a `Entity`; lê qualquer thread.

| Função | Para que serve |
|--------|----------------|
| `SharedEntityState(threads)` | Cria o mutex. |
| `drawInfo()` | Cópia do estado visual tirada sob o mutex (nunca vem pela metade). |
| `write(d)` *(private, friend `Entity`)* | Substitui o estado visual. |

## GameState, SharedGameState e StateQueue (`GameState.hpp`)

| Item | Função | Para que serve |
|------|--------|----------------|
| `Pos` | — | Struct: célula (x, y) e direção (dx, dy). |
| `GameState` | — | Instantânea imutável: menu, tick, modo, posições, quadro, HUD, flash, pastilhas piscando, pausa. |
| `SharedGameState` | `SharedGameState(threads)` | Cria o mutex. |
| | `read()` | Devolve o último estado publicado (`shared_ptr<const GameState>`). |
| | `write(s)` *(private, friend `Game`)* | Substitui o estado publicado. |
| `StateQueue` | `StateQueue(threads)` | Cria o mutex. |
| | `popAll()` | Retira todos os estados pendentes, do mais antigo ao mais novo. |
| | `push(s)` *(private, friend `Game`)* | Enfileira um estado; descarta o mais antigo se a fila (capacidade 8) estiver cheia. |

---

## Utilitários

| Classe | Função | Para que serve |
|--------|--------|----------------|
| `Menu` | `Menu(items)` | Cria o menu (lista não pode ser vazia). |
| | `move(delta)` | Move a seleção com wrap-around. |
| | `reset()` | Volta à primeira opção. |
| | `selected()` | Índice selecionado. |
| | `items()` | Textos das opções. |
| `DesiredDirection` | `set(dx, dy)` | Grava a direção pedida (atômico). Escrita pela thread de entrada. |
| | `get(dx, dy)` | Lê a direção pedida (atômico). Lida pela tarefa do `Player`. "Trava" no último valor. |
| `Difficulty` | `playerPeriodMs()` | Período do jogador em ms (= `tickMs`). |
| | `ghostPeriodMs()` | Período base dos fantasmas (`tickMs / ghostSpeed`). |
| | `forLevel(level)` *(static)* | Calcula todos os parâmetros da fase, cada um com limite mínimo/máximo. **Único lugar para balancear.** |
| `Direction.hpp` | `dirIndex(dx, dy)` | Converte vetor em índice 0..3 (cima, esquerda, baixo, direita); devolve 1 se inválido. Tabelas `kDX`, `kDY`, `kDirName`. |
| `Move` | — | Struct do passo planejado: `dir`, `setDir/newDx/newDy`, `ate`, `event`. |
