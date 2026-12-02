# Player (`Player.hpp` / `Player.cpp`)

Entidade controlada pelo jogador. Deriva de [[Entity]]. Começa virada para a **esquerda** e, a cada passo, vira conforme a direção pedida na entrada e come o que encontra.

```c++
Player(int startX, int startY, const DesiredDirection* input);
```

`input` é a fonte da direção pedida (ver [[Utilitarios#DesiredDirection|DesiredDirection]]). Com `nullptr`, o jogador segue em frente.

## Decisão do passo (`plan`)

1. Lê a direção desejada direto da entrada, **sem passar pelo `Game`**.
2. Se a célula nessa direção é passável (sem permissão para a porta), **vira** (`setDir`).
3. Converte a direção em índice (`dirIndex`) e tenta andar com `stepInMaze`, alterando o [[SharedMaze]].
4. Se andou, consome o item da célula de destino e o devolve em `Move::ate` (`.` ou `o`), para o [[Game]] pontuar.
5. Se bloqueado, devolve `Move{}` (fica parado).

> Como a direção desejada "trava" no último valor, soltar a inclinação não apaga o pedido: o jogador faz a curva assim que a passagem estiver livre, como no jogo original.

O sprite é `SpriteKind::Player`, definido em `describe()`.

Ver também: [[jogo]], [[Entity]].
