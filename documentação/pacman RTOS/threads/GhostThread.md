# GhostThread (`characters/GhostThread.hpp` / `.cpp`)

Fantasma genérico: [[EntityThread]] com prioridade `prio::Ghost` (3; os 4 empatam e se revezam). Cuida do movimento e dos estados; cada subclasse define **apenas a estratégia de alvo**.

## Modos

```c++
enum class GhostMode { House, Leave, Normal, Eaten };
```

| Modo | Comportamento em `plan` |
|------|-------------------------|
| `House` | Parado na casa; pede liberação (`Release`) quando `collectedPercent() >= releasePct_` |
| `Leave` | Segue BFS até a saída `X`; ao chegar, `EnterNormal` (vira para a esquerda) |
| `Normal` | Escolhe a direção com `chooseNormalDir` |
| `Eaten` | Só olhos: segue BFS até a casa (`ghostHome`); ao chegar, `EnterLeave` |

Mais a flag `fright_` (assustado), que vale em `Normal`/`Leave`.

## Configuração e estados

| Método | O que faz |
|--------|-----------|
| `configure(x, y, releasePct, startsOutside)` | Posição e regra de saída da fase (antes de `reset()`). Nasce olhando para a esquerda se fora da casa; senão parado |
| `reset()` | Modo inicial (`Normal` se nasce fora, senão `House`), sem medo, sem bloqueio, sólido no mapa; publica |
| `frighten()` | Assusta (ignorado em `House`/`Eaten`) e inverte a direção |
| `clearFright()` | Acaba o medo e republica |
| `eat()` | Vira olhos (`Eaten`), sem medo, **etéreo** no mapa (`setGhostSolid(false)`) |
| `reverse()` | Inverte a direção (só em `Normal`) e publica |
| `speedFactor()` | 0,5 se assustado em `Normal` (o dobro do tempo entre passos); senão 1 |
| `mode()`, `frightened()`, `collidable()` | Consultas; `collidable()` = `Normal` ou `Leave` |

## `plan` e `apply`

`plan` monta o `Move` conforme o modo. Eventos de troca de modo (`Release`, `EnterNormal`, `EnterLeave`) viajam em `Move::event` e são aplicados em `apply`:

| Evento | Efeito em `apply` |
|--------|-------------------|
| `Release` | `Leave` |
| `EnterNormal` | `Normal` |
| `EnterLeave` | `Leave`, sem medo, volta a ser sólido |

Se `m.dir >= 0`, anda com `stepInMaze(dir, door, avoidGhosts)`:

- `door` = verdadeiro em `Leave` e `Eaten` (a porta da casa só abre para sair/voltar);
- `avoidGhosts` = não entra em célula de outro fantasma (olhos atravessam). Se ficar barrado `kMaxBlocked = 3` ciclos seguidos, passa a atravessar para não travar na porta.

## `chooseNormalDir`

Em cada passo considera as direções livres (passáveis e sem outro fantasma), **sem inverter**:

- Sem opção: só volta se estiver livre; senão espera (`-1`).
- Assustado: escolhe ao acaso (gerador próprio `rng_`).
- Normal: alvo = `scatterTarget` se `world.scatter`, senão `chaseTarget`; escolhe a opção de menor distância euclidiana ao quadrado.

`describe`: olhos (`GhostEyes`) se `Eaten`, assustado (`GhostScared`) se com medo, senão `Ghost` com `id = spriteId_`.

## Estratégias

Cada subclasse é `final`, tem `kIndex` fixo e só implementa `chaseTarget` e `scatterTarget` (alvos em células, podendo cair fora do mapa):

| Classe | Índice | Sprite | Perseguição | Dispersão |
|--------|--------|--------|-------------|-----------|
| `ChaserThread` | 1 | 0 | A célula do jogador | Canto superior direito |
| `AmbushThread` | 2 | 1 | 4 células à frente do jogador | Canto superior esquerdo `(2, -2)` |
| `FlankThread` | 3 | 2 | Reflexo da posição do Chaser em torno do ponto 2 células à frente do jogador | Canto inferior direito `(largura-1, altura)` |
| `ShyThread` | 4 | 3 | O jogador se estiver a mais de 8 células (distância² > 64); senão o canto de dispersão | Canto inferior esquerdo `(0, altura)` |

Construtor de cada uma: `(Game& game, IRandomAdapter& random)`. A posição do jogador e do Chaser vem do `GameState` (`world.player`, `world.chaser`).

Ver também: [[threads]], [[EntityThread]], [[EntityManager]], [[Ghost]], [[Maze]].
