# PlayerThread (`characters/PlayerThread.hpp` / `.cpp`)

O jogador: [[EntityThread]] de índice `kIndex = 0`, prioridade `prio::Player` (4), nome de tarefa `"Player"`. Classe `final`.

Vira conforme a direção pedida pela entrada, come o que encontra e **avança o relógio do jogo** (pontuação, fim do medo, alternância dispersão/perseguição).

```c++
PlayerThread(Game& game, const DesiredDirection* input);
void configure(int x, int y); // posição inicial da fase; começa virado para a esquerda (-1, 0)
```

`input` é de onde lê a direção (`nullptr` = segue em frente) e deve viver mais que a thread. A inclinação **não** passa pelo `Game`: a thread lê `DesiredDirection` direto (valor atômico gravado pela ISR do acelerômetro via [[ActionQueue]]).

## `plan`

1. Lê a direção desejada (`input_->get`).
2. Se a célula nessa direção é passável, vira (`Move::setDir`).
3. Tenta andar com `stepInMaze(d, false)` (altera o mapa compartilhado; porta fechada).
4. Se andou, consome o item da célula de destino (`maze_->consume`) e guarda em `Move::ate`.

## `afterMove` (regras do passo do jogador)

| Comido (`m.ate`) | Efeito |
|------------------|--------|
| `.` | `addScore(10)` |
| `o` | `addScore(50)` + `powerUp()` |

Sempre incrementa `tick_` do `Game` (base do pisca-pisca das pastilhas).

## `afterCollisions` (relógio do jogo)

Só no passo do jogador, depois das colisões e se ainda em `Playing`:

- Se `frightTimer_ > 0`: decrementa; ao chegar a 0, `entities_.clearFright()`.
- Senão, decrementa `modeTimer_`; ao chegar a 0, alterna `scatter_` (dispersão ↔ perseguição), reinicia o timer com `scatterTicks` ou `chaseTicks` da dificuldade e chama `entities_.reverseGhosts()`.

A alternância fica **pausada** enquanto há fantasmas assustados.

`describe` define o sprite `SpriteKind::Player`.

Ver também: [[threads]], [[EntityThread]], [[Player]], [[Game]], [[Utilitarios]].
