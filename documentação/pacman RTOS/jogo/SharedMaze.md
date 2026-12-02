# SharedMaze (`SharedMaze.hpp`)

Envoltório thread-safe de um [[Maze]]. Todas as entidades (cada uma na sua thread) e o [[Game]] leem e alteram **o mesmo mapa**, então todo acesso passa por um mutex e **cada método é atômico**.

O mutex é criado pelo `IThreadAdapter` (`createMutex()`), o que permite usar o mutex do FreeRTOS na placa.

## Como funciona

Cada método trava o mutex e delega ao método de mesmo nome em `Maze`, com a mesma semântica de parâmetros e retorno. As leituras simples usam um auxiliar `read(f)`, que executa `f(maze_)` com o mutex travado.

## Métodos

| Tipo | Métodos |
|------|---------|
| Escrita | `load`, `consume`, `clearEntities`, `place`, `moveEntity`, `setGhostSolid` |
| Leitura | `passable`, `bfsDir`, `ghostAt`, `width`, `height`, `collectedPercent`, `dotsLeft`, `playerStart`, `ghostSpawn`, `ghostExit`, `ghostHome` |

- `load(m)` instala um mapa novo no início da fase, **copiando-o** (assim o original na biblioteca continua intacto).
- `moveEntity` é o ponto crítico: checa o destino e troca a ocupação **numa só operação atômica**. Sem isso, dois fantasmas poderiam entrar na mesma célula.

## Snapshot para o desenho

`SharedMaze` implementa `IMapProvider`. O método `snapshot()` devolve um `shared_ptr<const ITileSource>` com uma **cópia consistente** do mapa naquele instante. A thread gráfica desenha dessa cópia, sem segurar o mutex enquanto desenha e sem nunca ver o mapa pela metade.

> O mapa **não** viaja dentro do quadro publicado pelo `Game`: o `GraphicsManager` o coleta sozinho por `Game::map()`.

Ver também: [[jogo]], [[Maze]], [[Entity]].
