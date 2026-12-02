# Entity (`Entity.hpp` / `Entity.cpp`)

Classe base abstrata de tudo que se move no labirinto: o [[Player]] e os [[Ghost]]s. Guarda posição, direção e os dados de interpolação do movimento. Cuida da lógica e **publica o próprio estado visual** em um [[GameState#SharedEntityState|SharedEntityState]], no qual só ela escreve. Quem desenha é o `GraphicsManager`, que lê esse estado.

## Decidir e executar

O movimento é dividido em duas fases:

| Método | Onde roda | O que faz |
|--------|-----------|-----------|
| `plan(world)` (virtual puro) | Thread da entidade | **Decide** o próximo movimento, lendo o estado publicado e o mapa. Já altera o mapa compartilhado (`stepInMaze`), mas não o estado visível da entidade. |
| `apply(move, nowUs, periodMs)` | Mesma tarefa, logo depois | **Executa** o movimento: atualiza direção e posição, registra origem, instante e duração, e publica. |

`Move{}` (vazio) significa ficar parado. Ver [[Utilitarios#Move|Move]].

```c++
const Move m = e.plan(*shared_.read());   // decide
e.apply(m, threads_.nowUs(), periodMs);   // executa
```

## Ligações

- `bindMaze(SharedMaze&, id)`: liga a entidade ao [[SharedMaze]] e define seu `id` (bit na camada de ocupação). A entidade não é dona do mapa.
- `bindView(SharedEntityState&)`: liga ao local onde publica o estado visual e já publica o estado atual.

## Membros principais

| Membro | Significado |
|--------|-------------|
| `x_`, `y_` | Célula atual |
| `px_`, `py_` | Célula anterior (usada em colisões) |
| `ox_`, `oy_` | De onde o último movimento partiu (usada no desenho) |
| `dx_`, `dy_` | Direção atual |
| `moveStartUs_` | Instante em que o último movimento começou |
| `periodUs_` | Duração do movimento, igual ao tempo entre execuções |

`moveStartUs_` e `periodUs_` permitem ao `GraphicsManager` **interpolar** a posição entre duas células, para o movimento parecer contínuo.

## Métodos protegidos

| Método | Função |
|--------|--------|
| `beginStep()` | Guarda a célula atual como anterior, no início de cada passo |
| `moveDir(d, mazeWidth)` | Anda uma célula localmente, com *wrap* horizontal (túnel). **Não consulta o mapa.** |
| `stepInMaze(d, door, avoidGhosts)` | Pede ao mapa compartilhado para mover a entidade uma célula, com *wrap*. Retorna `false` se bloqueada (o mapa não muda). `door` permite atravessar a porta da casa; `avoidGhosts` recusa células com outro fantasma. |
| `publish()` | Escreve o estado visual na view, se houver. Chamar sempre que algo visível mudar. |
| `describe(info)` (virtual puro) | Cada subclasse define o tipo de sprite |

## Outros pontos

- `reset()` (virtual) volta à posição e direção iniciais, com movimento "já terminado" (`periodUs_ = 1`), de modo que o desenho fica parado na célula, e publica.
- `speedFactor()` (virtual, padrão 1.0) é o multiplicador de velocidade. O `Game` divide o período base por ele.
- `World` é um alias de [[GameState]]: o que a entidade vê ao planejar um passo, somente leitura.

Ver também: [[jogo]], [[Game]], [[Player]], [[Ghost]].
