# Utilitários da pasta `game`

Arquivos pequenos e de propósito único que dão suporte ao [[Game]] e às entidades.

## Direction (`Direction.hpp`)

Tabelas de direção, indexadas de 0 a 3:

| Índice | Direção | `kDX` | `kDY` | `kDirName` |
|--------|---------|-------|-------|------------|
| 0 | Cima | 0 | -1 | `up` |
| 1 | Esquerda | -1 | 0 | `left` |
| 2 | Baixo | 0 | 1 | `down` |
| 3 | Direita | 1 | 0 | `right` |

`dirIndex(dx, dy)` converte um vetor no índice correspondente. Se o vetor não for uma das 4 direções, devolve `1` (esquerda).

## Move (`Move.hpp`)

Resultado de um passo planejado por uma entidade: a entidade **decide** (na própria thread) e o `Game` **executa**.

| Campo | Significado |
|-------|-------------|
| `dir` | Índice da direção a andar uma célula; `-1` = fica parado |
| `setDir`, `newDx`, `newDy` | Muda a direção atual, mesmo sem andar |
| `ate` | Item comido: `'.'` ou `'o'`; `0` = nada (usado pelo `Game` para pontuar) |
| `event` | Evento específico da entidade (por exemplo, mudança de modo de um [[Ghost]]) |

## DesiredDirection (`DesiredDirection.hpp`)

Direção pedida pelo jogador (inclinação). Escrita pelo lado da entrada e lida pela thread do [[Player]], **sem mutex**.

- Os componentes `(dx, dy)`, cada um em -1, 0 ou 1, são empacotados em um único inteiro (`(dx+1)*3 + (dy+1)`) dentro de um `std::atomic<int>`. Assim uma leitura nunca vê `dx` de um pedido e `dy` de outro.
- **Trava** no último valor: soltar a inclinação não apaga o pedido, e o jogador faz a curva assim que for possível.
- Começa apontando para a esquerda.

## Difficulty (`Difficulty.hpp`)

Todos os parâmetros que mudam de fase para fase. **Para ajustar o balanceamento, mexa apenas em `forLevel()`.**

| Parâmetro | Fase 1 | Evolução com a fase (`n` = fases vencidas) | Limite |
|-----------|--------|--------------------------------------------|--------|
| `tickMs` (duração de um passo) | 125 ms | `125 - 5n` | mínimo 80 ms |
| `ghostSpeed` | 0,70 | `0,70 + 0,05n` | máximo 1,00 |
| `frightTicks` (duração do medo) | 56 | `56 - 6n` | mínimo 8 |
| `scatterTicks` (dispersão) | 56 | `56 - 6n` | mínimo 16 |
| `chaseTicks` (perseguição) | 160 | `160 + 20n` | máximo 400 |
| `releaseScale` (liberação dos fantasmas) | 1,00 | `1,00 - 0,10n` | mínimo 0,30 |

**Velocidade** é o tempo entre duas execuções da entidade, e cada execução anda sempre 1 célula. Quanto **maior** o período, **menor** a velocidade:

- `playerPeriodMs()` = `tickMs`
- `ghostPeriodMs()` = `tickMs / ghostSpeed` (maior que o do jogador enquanto `ghostSpeed < 1`)

## Menu (`Menu.hpp`)

Lista de opções com uma selecionada, usada nos menus principal e de pausa. Não desenha nada.

- `move(delta)` move a seleção com *wrap-around* (do fim volta ao início, e vice-versa).
- `reset()` volta à primeira opção.
- `selected()` e `items()` expõem o estado.

> O construtor exige uma lista **não vazia**: `move()` divide pelo número de itens.

Ver também: [[jogo]].
