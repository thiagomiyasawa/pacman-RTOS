# GameState e SharedEntityState (`GameState.hpp`, `SharedEntityState.hpp`)

Estruturas que o jogo **publica** para quem precisa lê-lo: as entidades, ao planejar um passo, e o `GraphicsManager`, ao desenhar. O princípio é sempre o mesmo: **um único escritor** e leitores que recebem uma **cópia imutável** tirada sob mutex.

## GameState

Instantânea completa do estado do jogo. Ver [[Game]] para quem a monta (`buildState`).

| Campo | Conteúdo |
|-------|----------|
| `menu`, `menuInfo`, `menuTick` | Dados do menu principal |
| `tick`, `scatter` | Contador de passos e fase atual (dispersão ou perseguição) |
| `player`, `chaser` | Posição e direção do jogador e do `Chaser` (usadas pelas estratégias dos fantasmas) |
| `frame` | Dados do quadro: fase, escala da célula, origem, medo, progresso da morte |
| `hud` | Pontos, recorde, fase, vidas, mensagem |
| `flash`, `pellets` | Efeitos visuais: tela piscando na vitória, pastilhas piscando |
| `paused`, `pauseInfo` | Menu de pausa |

`Pos` agrupa posição `(x, y)` e direção `(dx, dy)` de uma entidade.

O estado visual de cada entidade **não** vem aqui: cada uma publica o seu em um `SharedEntityState`.

## SharedGameState

Guarda o **último** estado publicado, como `shared_ptr<const GameState>`.

- `read()`: qualquer thread, protegido por mutex; devolve o ponteiro imutável.
- `write()`: privado; só o `Game` (`friend`) escreve.

As entidades usam `read()` em `plan()`. Como o estado é imutável, uma entidade nunca vê o `Game` no meio de uma atualização.

## StateQueue

Fila de quadros: o `Game` **posta** um estado completo sempre que algo muda, e a thread gráfica **consome**.

- `popAll()` retira todos os estados pendentes, do mais antigo ao mais novo.
- `push()` é privado (só o `Game`). A fila é **limitada a 8 itens** (`kCapacity`): se a thread gráfica atrasar, o estado mais antigo é descartado, em vez de a fila crescer sem limite.

## SharedEntityState

Estado visual (`DrawInfo`) de **uma** entidade.

- Escreve: só a própria entidade (`write()` é privado e só [[Entity]] é `friend`).
- Lê: o `GraphicsManager`, como `IDrawable`, de qualquer thread.
- `drawInfo()` devolve uma cópia tirada sob mutex.

Cada entidade tem o seu, então a gerência gráfica coleta cada personagem direto da fonte, sem depender do quadro do `Game`. Isso permite que cada entidade se atualize no próprio ritmo.

Ver também: [[jogo]], [[Game]], [[Entity]].
