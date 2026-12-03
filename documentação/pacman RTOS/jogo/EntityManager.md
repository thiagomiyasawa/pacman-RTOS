# EntityManager (`EntityManager.hpp` / `EntityManager.cpp`)

Agrupa tudo o que o jogo faz com o **jogador e os fantasmas**. É um membro do [[Game]] (`entities_`), declarado **por último** para ser juntado/destruído antes dos demais.

Responsabilidades:

- criar os 5 personagens (entidade + thread, **uma classe por personagem**) e o estado visual de cada um;
- configurar a cada fase, reposicionar, iniciar e encerrar as tarefas;
- efeitos em grupo (assustar, acalmar, inverter fantasmas) e detecção de colisões;
- ler o estado visual (para o quadro) e as posições.

Não conhece pontuação, vidas nem telas: **devolve o que aconteceu** e o `Game` decide.

## Personagens

`kCount = 5`. O índice é o mesmo id da ocupação do [[Maze]] e do estado visual.

| Índice | Classe | Tipo |
|--------|--------|------|
| 0 | `PlayerThread` | Jogador |
| 1 | `ChaserThread` | Fantasma |
| 2 | `AmbushThread` | Fantasma |
| 3 | `FlankThread` | Fantasma |
| 4 | `ShyThread` | Fantasma |

Membros:

| Membro | Função |
|--------|--------|
| `views_` | Um `SharedEntityState` por entidade (cada uma escreve só no seu) |
| `player_`, `ghosts_` | Ponteiros não-donos para os personagens |
| `threads_` | `unique_ptr<EntityThread>`: **dono** de todos (declarado por último) |

## Construção e encerramento

```c++
EntityManager(Game& game, IThreadAdapter& threads, IRandomAdapter& random,
              const DesiredDirection* direction, SharedMaze& maze);
```

Cria as visões e os personagens (ociosos até `start()`), e liga cada um ao mapa compartilhado (`bindMaze`) e ao seu estado visual (`bindView`). `threads`, `random`, `direction` e `maze` devem viver mais que o gerenciador.

| Método | O que faz |
|--------|-----------|
| `start(threads)` | Inicia as tarefas. Chamado pelo `Game` só depois de tudo construído e configurado |
| `join()` | Junta as tarefas e destrói os personagens (as tarefas usam membros das classes derivadas). O `Game` sinaliza `shutdown_` antes. O destrutor também chama `join()` |

## Configuração por fase

- `configure(level)`: lê do mapa as posições iniciais. O jogador nasce em `P`. Os fantasmas: o Chaser em `X` (já em jogo, 0%) e os demais na casa com a % de liberação de `level.releasePct(...)`:

| Fantasma | % base | Nascimento |
|----------|--------|-----------|
| Chaser | 0 | Saída (`X`) |
| Ambush | 10 | Marcador `1` |
| Flank | 30 | Marcador `2` |
| Shy | 50 | Marcador `3` |

- `reset(maze)`: limpa as entidades do mapa, chama `reset()` em cada personagem e o coloca na posição inicial (`maze.place`).

Os personagens são **os mesmos a cada fase**; só são reconfigurados.

## Velocidade

`periodOf(i, diff)` = período base (jogador: `playerPeriodMs()`; fantasma: `ghostPeriodMs()`) dividido pelo `speedFactor()` da entidade. É o que a `EntityThread::cycle` devolve ao escalonador.

## Efeitos em grupo

| Método | Efeito |
|--------|--------|
| `frighten()` | Assusta todos os fantasmas |
| `clearFright()` | Acaba o medo de todos |
| `reverseGhosts()` | Inverte a direção de todos (troca dispersão/perseguição) |

## Colisões

`checkCollisions(int& eaten)`: para cada fantasma `collidable()`, há colisão se ocupam a **mesma célula** ou **trocaram de posição** no mesmo passo.

- Fantasma **assustado**: é comido (`eat()`) e conta em `eaten`; segue verificando.
- Fantasma **normal**: retorna `true` (jogador atingido) e a verificação para.

O `Game::checkCollisions` converte `eaten` em pontos de combo (200, 400, 800, 1600) e, se o jogador foi atingido, passa `Playing` → `Dying`.

## Leitura

| Método | Retorno |
|--------|---------|
| `drawInfos()` | `DrawInfo` de cada entidade (0 = jogador, 1..4 = fantasmas), para o quadro |
| `playerPos()` | Posição do jogador |
| `chaserPos()` | Posição do Chaser (alvo dos outros fantasmas) |

Ver também: [[jogo]], [[Game]], [[Level]], [[Entity]], [[Player]], [[Ghost]], [[GameState]].
