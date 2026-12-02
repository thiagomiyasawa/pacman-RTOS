# Pasta `game` (lógica do jogo)

Contém toda a lógica do Pac-Man: regras, fases, pontuação, personagens e labirinto. Nada aqui desenha na tela ou lê hardware: o desenho fica em `graphics/` e a entrada em `input/`. A pasta só se comunica com o mundo externo pelas interfaces em `ports/` (threads, aleatório) e por estruturas compartilhadas.

Instanciada por [[main]], que entrega ao `Game` os mapas, a fonte de direção, o adapter de threads e o de aleatoriedade.

## Mapa dos arquivos

| Arquivo | Nota | Papel |
|---------|------|-------|
| `Game.hpp/.cpp` | [[Game]] | Orquestrador: máquina de estados, fases, pontuação, colisões e threads das entidades |
| `Entity.hpp/.cpp` | [[Entity]] | Classe base de tudo que se move no labirinto |
| `Player.hpp/.cpp` | [[Player]] | Entidade controlada pelo jogador |
| `Ghost.hpp/.cpp` | [[Ghost]] | Fantasma genérico e as 4 estratégias de perseguição |
| `Maze.hpp/.cpp` | [[Maze]] | Labirinto: carga do mapa, regras de passagem, ocupação e caminho mínimo |
| `SharedMaze.hpp` | [[SharedMaze]] | `Maze` protegido por mutex, compartilhado entre threads |
| `GameState.hpp` | [[GameState]] | Estado publicado do jogo e fila de quadros para a thread gráfica |
| `SharedEntityState.hpp` | [[GameState]] | Estado visual de uma entidade, protegido por mutex |
| `Difficulty.hpp` | [[Utilitarios]] | Parâmetros de dificuldade por fase |
| `DesiredDirection.hpp` | [[Utilitarios]] | Direção pedida pelo jogador (atômica) |
| `Direction.hpp`, `Move.hpp`, `Menu.hpp` | [[Utilitarios]] | Tabelas de direção, resultado de um passo e menus |

## Como as partes se encaixam

```
 Mapas (txt) ──► Maze ──► SharedMaze  ◄────────────┐ (todas leem e alteram, com mutex)
                              ▲                      │
 Entrada ─► DesiredDirection  │                      │
                │             │                      │
                ▼             │                      │
 Player ──┐                   │                      │
 Ghost x4 ┴─ Entity ──────────┘                      │
   │  plan() decide, apply() executa                 │
   │  publica ──► SharedEntityState ──► GraphicsManager
   ▼
 Game (regras, pontos, colisões)
   publica ──► SharedGameState / StateQueue ──► GraphicsManager
```

## Modelo de concorrência

O jogo roda em várias tarefas periódicas do escalonador (`IThreadAdapter`):

- **Uma tarefa por entidade** (`Player`, `Chaser`, `Ambush`, `Flank`, `Shy`), cada uma no seu próprio período. A velocidade de uma entidade é o tempo entre duas execuções, e cada execução anda exatamente **uma célula**.
- **Thread de UI** (`Game`): cuida das telas (menu, pausa, "pronto", morte, vitória, fim de jogo) e dorme enquanto a partida está rodando.
- **ISRs** dos botões: só pausam de forma atômica ou enfileiram uma ação.

Regras para evitar corrida de dados:

1. O estado da fase (`state_`) é `std::atomic`, e as transições concorrentes usam *compare-exchange* (`goTo`).
2. Um mutex (`rules_`) serializa o passo de cada entidade e as ações da UI.
3. Cada dado compartilhado tem **um único escritor**: o mapa é alterado só pelas entidades e pelo `Game` (via `SharedMaze`); o estado do jogo só pelo `Game`; o estado visual de cada entidade só por ela mesma. Quem lê recebe uma **cópia imutável**.

## Identificadores dos personagens

Usados na camada de ocupação do [[Maze]] (bitmask de 8 bits):

| id | Personagem |
|----|------------|
| 0 | Jogador |
| 1 | Chaser (perseguidor) |
| 2 | Ambush (emboscada) |
| 3 | Flank (flanco) |
| 4 | Shy (tímido) |
