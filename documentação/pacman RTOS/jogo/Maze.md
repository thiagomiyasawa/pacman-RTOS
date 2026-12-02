# Maze (`Maze.hpp` / `Maze.cpp`)

Labirinto carregado de texto: grade de tiles, camada de ocupação por personagens, regras de passagem e busca de caminho mínimo. **Não desenha nada**: expõe os tiles pela interface `ITileSource`, que o `GraphicsManager` consome.

Não é thread-safe. Em jogo, ele é usado dentro de um [[SharedMaze]].

## Formato do arquivo de mapa

Uma linha por fileira. Linhas vazias e linhas iniciadas por `;` são ignoradas.

| Caractere | Significado |
|-----------|-------------|
| `#` | Parede |
| `.` | Ponto |
| `o` | Pastilha de poder |
| `-` | Porta da casa dos fantasmas |
| (espaço) | Vazio ou túnel (nas bordas, faz *wrap*) |
| `P` | Início do jogador (exatamente 1) |
| `X` | Saída da casa, onde o 1º fantasma nasce (exatamente 1) |
| `1` `2` `3` | Posições iniciais dos outros fantasmas dentro da casa (exatamente 1 de cada). A posição `1` é também o ponto de retorno dos fantasmas comidos. |

## Carregamento e validação

`loadFromFile(path, error)` lê o arquivo e delega a `loadFromText(text, error)`. Esta faz, em ordem:

1. Separa as linhas, ignorando vazias e comentários.
2. Iguala as larguras, completando com espaços (editores costumam cortar espaços do fim, o que apagaria o túnel).
3. Exige tamanho mínimo de **5x5**.
4. Valida os caracteres e conta os marcadores. `P`, `X`, `1`, `2` e `3` devem aparecer **exatamente uma vez**. Os marcadores viram espaço no layout.
5. Exige **pelo menos um ponto**.
6. Faz um BFS a partir do jogador e confere que **todos os pontos são alcançáveis**.

O mapa só é instalado se tudo for válido; senão `error` recebe a mensagem (com linha e coluna quando aplicável) e o método retorna `false`.

## Estado interno

| Membro | Significado |
|--------|-------------|
| `layout_` | Mapa original, sem marcadores |
| `grid_` | Estado atual (pontos comidos viram espaço) |
| `occ_` | Ocupação por célula, um bitmask dos personagens (ids 0..7) |
| `ethereal_` | Bitmask dos fantasmas atravessáveis (comidos) |
| `dots_` / `totalDots_` | Pontos restantes / pontos no início da fase |

`reset()` restaura a grade a partir do layout, zera a ocupação e recalcula os contadores.

## Regras de passagem

`passable(x, y, door)`:

- `x` faz *wrap* (túnel horizontal); `y` fora da grade **não** passa.
- Parede (`#`) nunca passa.
- Porta (`-`) só passa com `door = true`.

## Ocupação por personagens

Cada célula guarda um bitmask dos personagens presentes (ids em [[jogo#Identificadores dos personagens|jogo]]). Os personagens se movem **alterando o mapa**:

- `place(id, x, y)` coloca um personagem; `clearEntities()` remove todos.
- `moveEntity(id, fx, fy, tx, ty, door, avoidGhosts)` tira o `id` da origem e o coloca no destino, se o destino for passável. Com `avoidGhosts`, também recusa se houver outro fantasma sólido lá. Retorna `false` se bloqueado, sem alterar nada.
- `ghostAt(x, y, exceptId)`: há um fantasma **sólido**, que não seja `exceptId`, na célula?
- `setGhostSolid(id, solid)`: fantasma "etéreo" (olhos voltando para casa) não bloqueia nem é bloqueado por outros fantasmas.
- `kGhostMask = 0x1E` (ids 1..4; o 0 é o jogador).

## Busca de caminho

`bfsDir(sx, sy, tx, ty)` faz uma busca em largura e devolve o índice (0..3) da direção do **primeiro passo** do caminho mínimo. Retorna `-1` se já chegou ou não há caminho. Aqui a **porta é atravessável**, pois quem usa o BFS (os fantasmas) precisa sair e voltar à casa.

## Pontos

- `consume(x, y)`: come o ponto ou pastilha da célula e devolve `'.'`, `'o'` ou `0`.
- `dotsLeft()`: pontos restantes.
- `collectedPercent()`: porcentagem (0..100) já comida, usada para liberar os fantasmas.

## Interface para a thread gráfica

`tileWidth()`, `tileHeight()` e `tile(x, y)` implementam `ITileSource`, expondo o estado atual da grade.

Ver também: [[jogo]], [[SharedMaze]], [[Utilitarios#Direction|Direction]].
