# Ghost (`Ghost.hpp` / `Ghost.cpp`)

Fantasma genérico: cuida do movimento e dos modos (casa, saída, normal, comido, assustado). Deriva de [[Entity]]. Cada subclasse define **apenas a sua estratégia de alvo**.

## Modos (`GhostMode`)

| Modo | Descrição | Colide com o jogador? |
|------|-----------|-----------------------|
| `House` | Parado na casa, esperando a liberação | Não |
| `Leave` | Saindo da casa, seguindo o caminho mínimo até a saída | Sim |
| `Normal` | Em jogo: persegue ou dispersa | Sim |
| `Eaten` | Foi comido: só os olhos voltam para a casa | Não |

Além do modo, existe o estado **assustado** (`fright_`), que só vale em `Normal` e `Leave`.

```
House ──(% de pontos comidos)──► Leave ──(chegou na saída)──► Normal
                                   ▲                              │ comido
                                   └──(chegou em casa)── Eaten ◄──┘
```

## Decisão do passo (`plan`)

| Modo | Comportamento |
|------|---------------|
| `House` | Pede liberação (`Release`) quando `collectedPercent() >= releasePct_` |
| `Leave` | Segue o BFS até a saída (`ghostExit`); ao chegar, vira `Normal` virado à esquerda |
| `Eaten` | Segue o BFS até a casa (`ghostHome`); ao chegar, volta a `Leave` |
| `Normal` | Escolhe a direção em `chooseNormalDir()` |

Depois tenta andar no mapa compartilhado. A porta só abre em `Leave` e `Eaten`.

### Anti-impasse

Um fantasma não entra na célula de outro: espera. Se ficar barrado por `kMaxBlocked` (3) ciclos seguidos, por exemplo dois frente a frente na porta da casa, passa a atravessar o outro para não travar para sempre. Os olhos (`Eaten`) sempre atravessam os demais.

## Comunicação `plan()` → `apply()`

Mudanças de modo viajam em `Move::event` e são aplicadas em `apply()`, na ordem certa com a atualização da posição:

| Evento | Efeito em `apply()` |
|--------|---------------------|
| `Release` | `House` → `Leave` |
| `EnterNormal` | `Leave` → `Normal` |
| `EnterLeave` | `Eaten` → `Leave`, tira o medo e volta a ser sólido |

## Escolha de direção (`chooseNormalDir`)

Em cada passo:

1. Considera as 4 direções, **sem inverter** o sentido, que estejam passáveis e sem outro fantasma.
2. Se não há opção (beco ou fantasmas à frente), só volta se estiver livre; senão espera (`-1`).
3. **Assustado:** escolhe ao acaso entre as opções, com gerador próprio (`rng_`).
4. **Caso contrário:** calcula o alvo (dispersão ou perseguição, conforme `world.scatter`) e escolhe a opção com menor **distância euclidiana ao quadrado** até ele.

## Estado assustado e comido

| Método | Efeito |
|--------|--------|
| `frighten()` | Assusta (só em `Normal`/`Leave`) e inverte a direção |
| `clearFright()` | Encerra o medo e republica |
| `eat()` | Vira olhos (`Eaten`), tira o medo e deixa de ser **sólido** no mapa |
| `reverse()` | Inverte a direção; só tem efeito em `Normal` |
| `speedFactor()` | `0.5` se assustado em `Normal` (dobro do tempo entre passos); senão `1.0` |

Fantasma **sólido** bloqueia outros fantasmas. Os olhos ficam "etéreos" (ver `setGhostSolid` em [[Maze]]).

## Sprites

`describe()` escolhe: olhos (`GhostEyes`) se comido, assustado (`GhostScared`) se com medo, senão fantasma normal (`Ghost`) com o `spriteId` (a cor).

## As quatro estratégias

Todas usam o estado publicado (`World`) para obter posição e direção do jogador.

| Classe | Sprite | Alvo na perseguição | Canto na dispersão |
|--------|--------|---------------------|--------------------|
| `ChaserGhost` | 0 | A célula do jogador | Superior direito |
| `AmbushGhost` | 1 | 4 células à frente do jogador | Superior esquerdo |
| `FlankGhost` | 2 | Reflexo da posição do `Chaser` em torno do ponto 2 células à frente do jogador | Inferior direito |
| `ShyGhost` | 3 | O jogador, se estiver a mais de 8 células; senão o próprio canto de dispersão | Inferior esquerdo |

Os cantos de dispersão ficam **fora do mapa** (por exemplo `y = -2`), o que faz o fantasma circular nesse canto sem nunca alcançá-lo.

Ver também: [[jogo]], [[Entity]], [[Game]], [[Maze]].
