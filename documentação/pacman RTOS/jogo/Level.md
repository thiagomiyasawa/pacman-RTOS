# Level (`Level.hpp` / `Level.cpp`)

Agrupa a criação e o gerenciamento da **fase atual**. É um membro do [[Game]] (`level_`) e não conhece pontuação, vidas, telas nem entidades.

Responsabilidades:

- guardar a **biblioteca de mapas** e sortear o mapa de cada fase (sem repetir o anterior);
- guardar o **número da fase** e a [[Utilitarios#Difficulty|dificuldade]] correspondente;
- guardar o **mapa em jogo** (`SharedMaze`), compartilhado por todas as entidades;
- calcular as **dimensões da janela** (cabem no maior mapa da biblioteca);
- guardar as **constantes de layout** (`CELL`, `HUD_TOP`, ...). O `Game` as reexporta com os mesmos nomes.

## Construção

```c++
Level(std::vector<Maze> mazes, IThreadAdapter& threads, IRandomAdapter& random);
```

| Parâmetro | Uso |
|-----------|-----|
| `mazes` | Biblioteca de mapas já validados (pelo menos 1). |
| `threads` | Cria o mutex do [[SharedMaze]]. |
| `random` | O `Level` cria um gerador **próprio** (`random.create()`) só para o sorteio do mapa. |

`threads` e `random` devem viver mais que o `Level`. O construtor **não** instala nenhum mapa: chame `start()` antes de usar `maze()`.

## Constantes de layout (pixels)

| Constante | Valor | Significado |
|-----------|-------|-------------|
| `CELL` | 20 | Tamanho de uma célula |
| `HUD_TOP` | 48 | Altura do HUD superior |
| `HUD_BOTTOM` | 32 | Altura do HUD inferior |
| `MIN_WINDOW_W` | 560 | Largura mínima (menus); mapas maiores ampliam |
| `MIN_WINDOW_H` | 700 | Altura mínima |

## Início de fase

- `start(number)`: define o número, calcula `Difficulty::forLevel(number)` e chama `pickMaze()`.
- `next()`: atalho para `start(number() + 1)`.
- `pickMaze()` *(privada)*: sorteia um mapa **diferente do anterior** quando há mais de um (`currentMaze_` guarda o último) e instala uma **cópia limpa** em `maze_` (`SharedMaze::load`), com todos os pontos intactos.

Quem posiciona as entidades depois é o [[EntityManager]] (`configure` e `reset`), chamado pelo `Game::startLevel`.

## Consultas

| Método | Retorno |
|--------|---------|
| `number()` | Número da fase atual (começa em 1) |
| `difficulty()` | `Difficulty` da fase |
| `maze()` | `SharedMaze&` (e versão `const`) |
| `tickMs()` | Duração do passo lógico em ms (`diff_.tickMs`) |
| `releasePct(basePct)` | `basePct * releaseScale`: % de pontos comidos para um fantasma sair da casa, já ajustada pela fase |
| `windowWidth()` | Maior largura entre os mapas (mínimo `MIN_WINDOW_W`) |
| `windowHeight()` | Maior altura entre os mapas + HUDs (mínimo `MIN_WINDOW_H`) |

Mapas menores que o maior ficam centralizados pelo `Game::buildState`.

Ver também: [[jogo]], [[Game]], [[EntityManager]], [[Maze]], [[SharedMaze]], [[Utilitarios]].
