# Maze Chomper

Jogo estilo Pac-Man em C++17, projetado como **projeto final de sistemas embarcados**. Ele roda hoje no PC
(simulação com SDL2) e foi arquitetado para ser portado para uma **Black Pill (STM32) com FreeRTOS**, usando
acelerômetro e dois botões como entrada.

## Conceito

A ideia central é que o jogo **nunca fala direto com o sistema operacional nem com o hardware**. Tudo passa por
interfaces (*ports*), e cada plataforma fornece seus *adapters*:

| Port | Simulação (PC) | Black Pill |
|---|---|---|
| `IThreadAdapter` | `SimThreadAdapter` (thread "Kernel" que simula o escalonador: prioridades, períodos, uma CPU) | `FreeRTOSThreadAdapter` (esqueleto) |
| `IInterruptAdapter` | `SimInterruptAdapter` (thread "NVIC" simulada) | adapter de EXTI (a fazer) |
| `IGraphicsAdapter` | `SDL2GraphicsAdapter` | driver do display (a fazer) |
| `IInputAdapter` | `SDL2InputAdapter` (teclado simula acelerômetro + botões) | acelerômetro + GPIO (a fazer) |

O único lugar que sabe quais adapters estão em uso é o *composition root*, em [src/main.cpp](src/main.cpp).

## Arquitetura de execução

Todas as tarefas são criadas pelo escalonador do `IThreadAdapter` (maior número = mais prioritária, ver
[Priorities.hpp](src/threading/Priorities.hpp)):

| Tarefa | Prioridade | Função |
|---|---|---|
| Game (UI) | 5 | menus, pausa, morte, vitória, fim de jogo; **dorme** enquanto o jogo roda |
| Player | 4 | move o jogador no próprio período |
| Fantasmas (x4) | 3 | cada um anda no próprio período e aplica suas regras |
| Graphics | 1 | dona da janela; coleta mapa e quadros e desenha |

A entrada **não é thread de software**: botões e acelerômetro são **interrupções** (`IInterruptAdapter`). As ISRs são
curtas e não bloqueiam; elas enfileiram ações (`ActionQueue`) e acordam a thread de UI. Uma ISR sempre preempta
qualquer tarefa.

| Interrupção | Prioridade |
|---|---|
| Timer | 4 |
| Botões A/B e Quit | 3 |
| Acelerômetro | 2 |

## Estrutura do projeto

```
src/
  main.cpp          composition root
  game/             regras: Game, Maze, Entity, Player, Ghost, Difficulty, Menu, GameState...
  threading/        ActionQueue, MoveSlot, Critical, Priorities
  graphics/         GraphicsManager, SpriteSheet, Scene
  input/            InputManager
  ports/            interfaces (threads, interrupções, gráficos, entrada)
  adapters/         implementações (SDL2 + simulação; esqueleto FreeRTOS)
  assets/           acesso aos sprites embutidos
assets/             sprites PNG (jogador, fantasmas, animação de morte)
maps/               mapas em texto
tools/              sprite_packer (PNG -> array RGBA embutido no executável)
third_party/        stb_image.h
diagramaEstados.drawio   diagrama de estados do jogo
```

Os sprites PNG são convertidos em tempo de build pelo `sprite_packer` e **embutidos no executável**, sem
precisar de sistema de arquivos (importante para o microcontrolador).

## Compilando

Requisitos: CMake ≥ 3.16 e um compilador C++17 (testado com MinGW no Windows). O SDL2 é usado se estiver
instalado; caso contrário o CMake baixa e compila a versão 2.30.9 estaticamente.

```sh
cmake -S . -B build
cmake --build build
```

O executável `chomper` e a pasta `maps/` ficam na raiz de `build/`.

## Executando

```sh
./build/chomper                       # carrega todos os maps/*.txt; a cada fase sorteia um
./build/chomper maps/classic.txt      # apenas o mapa indicado
./build/chomper minha_pasta_de_mapas  # todos os .txt de uma pasta
```

### Controles (simulação)

| Tecla | Ação |
|---|---|
| Setas ou W A S D | inclinação do "acelerômetro" (direção do jogador) |
| Z | Botão A |
| X | Botão B |
| Esc / fechar janela | sair |

Com o jogo rodando, qualquer botão pausa. Nos menus, os botões navegam e confirmam.

## Mapas

Arquivos `.txt` em [maps/](maps/) (`classic`, `final_tiles`, `imagem`, 28x31). Linhas começando com `;` são
comentários. Legenda:

| Símbolo | Significado |
|---|---|
| `#` | parede |
| `.` | ponto |
| `o` | pastilha de poder |
| `-` | porta da casa dos fantasmas |
| espaço | vazio / túnel |
| `P` | início do jogador |
| `X` | saída da casa (1º fantasma) |
| `1` `2` `3` | posições dos demais fantasmas na casa |

## Dificuldade

Toda a progressão por fase fica em [Difficulty.hpp](src/game/Difficulty.hpp) (`Difficulty::forLevel`). A cada fase:

- passo do jogo: 125 ms → 80 ms
- velocidade dos fantasmas: 70% → 100% da do jogador
- duração da pastilha de poder diminui; fase de perseguição aumenta
- fantasmas saem da casa mais cedo

Velocidade é o **período** de cada tarefa (cada execução anda sempre 1 célula): quanto maior o período, mais lenta
a entidade.

## Portando para a Black Pill

1. Implementar `FreeRTOSThreadAdapter` (`xTaskCreate`, semáforos; não há variável de condição).
2. Implementar um adapter de interrupções (EXTI) para botões e acelerômetro.
3. Implementar `IGraphicsAdapter` e `IInputAdapter` para o display e o sensor.
4. Trocar os adapters em [src/main.cpp](src/main.cpp); as regras do jogo não mudam.
