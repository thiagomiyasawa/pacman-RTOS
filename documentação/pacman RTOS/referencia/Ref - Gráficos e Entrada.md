# Referência: gráficos e entrada

Voltar: [[Referência de funções]].

## GraphicsManager (`graphics/GraphicsManager.hpp`)

Único responsável por desenhar a cena. Coleta o estado (entidades, mapa, quadros) e desenha **só através de** `IGraphicsAdapter` (ver [[Ref - Ports]]).

### Ciclo de vida e ligações

| Função | Para que serve |
|--------|----------------|
| `GraphicsManager(port)` | Assume a posse do adapter gráfico. |
| `init(title, width, height)` | Inicializa o adapter e cria a janela. |
| `loadSprites()` | Cria as texturas dos sprites embutidos (via `Sprites`/`loadSprites`). `true` se todos foram criados. |
| `shutdown()` | Encerra o adapter e libera a janela. |
| `attachFrames(frames)` | Liga a fila de quadros que `render()` consome (não é dono). |
| `attachMap(map)` | Liga a fonte do mapa: o gerenciador pede `snapshot()` a cada quadro. |
| `attachEntities(entities)` | Registra as entidades desenháveis (jogador e fantasmas); cada uma é lida direto do `SharedEntityState`. |

### Quadro e cena

| Função | Para que serve |
|--------|----------------|
| `render()` | Desenha um quadro completo: consome a fila, interpola o movimento pelo tempo decorrido, desenha menu ou partida. Não faz nada se ainda não há quadro. |
| `pumpEvents()` | Processa eventos da janela. Só na thread gráfica (dona da janela). |
| `beginFrame(background)` | Inicia o quadro limpando a tela. |
| `drawMaze(maze, frame, flash, showPellets)` | Paredes, portas, pontos e pastilhas. `flash` pinta as bordas de branco (fase vencida); `showPellets=false` faz as pastilhas piscarem. |
| `drawEntities(entities, frame)` | Jogador e fantasmas: escolhe sprite, direção e animação conforme a fase; interpola a posição. |
| `drawHud(hud)` | Pontuação, recorde, nível, vidas e a mensagem central. |
| `drawMenu(menu, tick)` | Menu principal (ou tela de controles) com o desfile animado. |
| `drawPauseMenu(menu)` | Menu de pausa como overlay sobre a partida. |
| `endFrame()` | Finaliza e apresenta o quadro. |

### Primitivas e tempo

| Função | Para que serve |
|--------|----------------|
| `rect(x, y, w, h, c)` | Retângulo preenchido. |
| `circle(cx, cy, r, c)` | Círculo preenchido. |
| `triangle(a, b, c, color)` | Triângulo preenchido. |
| `text(x, y, s, scale, c)` | Texto com a fonte bitmap 5x7 embutida (minúsculas viram maiúsculas). |
| `textCentered(cx, y, s, scale, c)` | Texto centralizado horizontalmente em `cx`. |
| `textWidth(s, scale)` *(static)* | Largura em pixels de um texto. |
| `ticksMs()` | Milissegundos segundo o adapter. |
| `delayMs(ms)` | Espera pelo tempo dado (delegado ao adapter). |
| `drawSprite(id, cx, cy, size, angleDeg)` *(private)* | Sprite quadrado centralizado, com rotação. |

## Sprites e loadSprites (`graphics/SpriteSheet.hpp`)

| Item | Para que serve |
|------|----------------|
| `Sprites` | Struct com os `TextureId` já criados: `player[4]`, `death[12]`, `ghost[4][4][2]` (fantasma, direção, quadro), `scared[3]`, `eyes[4]`. |
| `loadSprites(port, out)` | Cria as texturas de todos os sprites pelo adapter. `false` se algum faltar ou for inválido (ids faltantes ficam negativos). |

## Interfaces e tipos de cena (`graphics/Scene.hpp`)

Contratos entre o jogo e o gráfico (o jogo **descreve**, o gráfico decide pixels).

| Item | Função | Para que serve |
|------|--------|----------------|
| `IDrawable` | `drawInfo()` | Estado visual atual de algo desenhável (`DrawInfo`). Implementada por `SharedEntityState`. |
| `ITileSource` | `tileWidth()`, `tileHeight()` | Dimensões do labirinto em células. |
| | `tile(x, y)` | Caractere do tile: `#` parede, `.` ponto, `o` pastilha, `-` porta, ` ` vazio. Implementada por `Maze`. |
| `IMapProvider` | `snapshot()` | Cópia consistente do mapa atual, pedida pela thread gráfica. Implementada por `SharedMaze`. |
| Structs | `DrawInfo`, `FrameInfo`, `HudInfo`, `MenuInfo` | Dados de entidade (com interpolação), quadro (fase, escala, origem, medo, morte), HUD e menus. |
| Enums | `GamePhase`, `SpriteKind`, `HudMessage` | Fases da partida, tipo de sprite e mensagem central. |

## InputManager (`input/InputManager.hpp`)

Traduz o hardware (acelerômetro + 2 botões, via `IInputAdapter`) em ações do jogo (`InputAction`: `Up/Down/Left/Right`, `ButtonA`, `ButtonB`, `Quit`).

| Função | Para que serve |
|--------|----------------|
| `InputManager(port, deadzone)` | Assume o adapter de entrada; `deadzone` (padrão 0,35) é a inclinação mínima para gerar direção. |
| `init()` | Inicializa o adapter. `false` se não há adapter. |
| `shutdown()` | Encerra o adapter. |
| `poll()` | Lê o hardware e devolve as ações do momento: Quit, botões A/B e, se a inclinação passar da zona morta, uma direção (eixo dominante). |
| `onButton(cb)` | Registra o callback chamado no instante da pressão dos botões (roda no contexto da interrupção). |
