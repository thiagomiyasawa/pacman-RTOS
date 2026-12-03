# Referência: threading, assets e ferramentas

Voltar: [[Referência de funções]]. Notas detalhadas das threads (incluindo `characters/`): [[threads]].

## Classes de thread (`threading/`)

Extraídas do `main()`: cada uma é dona de uma thread do sistema e do gerenciador correspondente.

### GameThread (`GameThread.hpp` / `.cpp`) — UI, prioridade `prio::Game`

| Função | Para que serve |
|--------|----------------|
| `GameThread(game, actions, threads)` | Cria a tarefa periódica e a registra no Game (`setUiThread`), para ISRs e entidades poderem acordá-la. |
| `join()` | Espera a tarefa terminar. |
| `cycle()` *(private)* | Drena os eventos das ISRs (`handleInput`), chama `update()` e `commit()`. Também posta o quadro (`commit()`). Retorna 0 (jogo terminou), `kFrameMs` = 16 ms (jogo rodando) ou `tickMs()` (telas). |

### GraphicsThread (`GraphicsThread.hpp` / `.cpp`) — desenho, prioridade `prio::Graphics`

Dona do `GraphicsManager` e da janela (o SDL exige criar e usar a janela na mesma thread).

| Função | Para que serve |
|--------|----------------|
| `GraphicsThread(game, threads, makeAdapter, title)` | Cria a tarefa; `makeAdapter` é a fábrica do adapter gráfico (escolhida no `main`, chamada dentro da thread). |
| `waitReady()` | Bloqueia até a inicialização terminar; `true` se o gráfico iniciou, `false` se falhou. |
| `join()` | Espera a tarefa terminar. |
| `cycle()` *(private)* | 1º ciclo: cria a janela, carrega sprites e liga a fila de quadros (que já traz mapa e entidades). Depois: se o jogo acabou, destrói a janela e encerra; senão `pumpEvents()` + `render()`. |

### InputThread (`InputThread.hpp` / `.cpp`) — entrada e hardware simulado

Dona do `InputManager`. A entrada em si são ISRs; a thread `HwSim` só simula o que não tem interrupção própria no PC.

| Função | Para que serve |
|--------|----------------|
| `InputThread(game, actions, irq, threads, adapter)` | Guarda as dependências; nada inicia antes de `start()`. |
| `start()` | Inicializa a entrada, registra/habilita as ISRs, liga o callback dos botões e cria a thread `HwSim`. `false` se o adapter falhar. |
| `join()` | Espera a `HwSim` terminar. |
| `attachIsrs()` *(private)* | Registra as ISRs de ButtonA/B, Quit e Accel e habilita as linhas. |
| `onButton(a)` *(private)* | ISR dos botões: pausa se o jogo está rodando; senão enfileira a ação e acorda a UI. |
| `hardwareLoop()` *(private)* | Corpo da `HwSim`: a cada ~2 ms lê o teclado e aciona `Irq::Quit` e `Irq::Accel`; ao sair, finaliza a entrada. |

## ActionQueue (`threading/ActionQueue.hpp`)

Ponte entre as ISRs e o jogo. **Eventos** (botões, Quit) vão para uma fila protegida por seção crítica (ISR não bloqueia); a **direção** vai para um `DesiredDirection` lido direto pelo `Player` (só o valor mais recente importa).

| Função | Para que serve |
|--------|----------------|
| `ActionQueue(irq)` | Guarda o adapter de interrupções usado nas seções críticas. |
| `push(actions)` | Chamada pelas ISRs: direções atualizam a direção desejada; as demais ações viram eventos enfileirados dentro de uma seção crítica. |
| `drainEvents()` | Retira todos os eventos pendentes (do mais antigo ao mais novo), esvaziando a fila, dentro de seção crítica. Chamada pela thread de UI. |
| `direction()` | Referência à direção desejada mais recente (entregue ao `Player`). |

## CriticalSection (`threading/Critical.hpp`)

Guarda RAII: interrupções mascaradas enquanto o objeto viver. Para dados compartilhados com ISRs.

| Função | Para que serve |
|--------|----------------|
| `CriticalSection(irq)` | Entra na seção crítica (`enterCritical`). |
| `~CriticalSection()` | Sai da seção crítica (`exitCritical`). |
| cópia / atribuição | Proibidas (`= delete`). |

## Prioridades (`threading/Priorities.hpp`)

Constantes (maior = mais urgente); não há funções.

| Espaço | Constante | Valor | Uso |
|--------|-----------|-------|-----|
| `pac::prio` (tarefas) | `Game` | 5 | Thread de UI: menus, pausa, fim de jogo (dorme com o jogo rodando). |
| | `Player` | 4 | Entidade do jogador. |
| | `Ghost` | 3 | Os 4 fantasmas (empate: revezam). |
| | `Graphics` | 1 | Desenho em segundo plano. |
| | `Isr` | 10 | Thread "NVIC" da simulação. |
| `pac::irqprio` (ISRs) | `Timer` | 4 | Tick do jogo: não pode atrasar. |
| | `Quit`, `Button` | 3 | Encerramento e botões A/B. |
| | `Accel` | 2 | Acelerômetro (o dado mais recente vale). |

## SpriteData (`assets/SpriteData.hpp`)

Sprites já convertidos em RGBA8 e embutidos no executável (gerados por `sprite_packer`).

| Item | Para que serve |
|------|----------------|
| `SpriteData` | Struct: `name`, `w`, `h`, `rgba` (w·h·4 bytes). |
| `kSprites[]`, `kSpriteCount` | Tabela gerada no build. |
| `findSprite(name)` | Procura um sprite pelo caminho relativo sem extensão (ex.: `"player_images/1"`); `nullptr` se não existir. |

## MapData (`assets/MapData.hpp`)

| Item | Para que serve |
|------|----------------|
| `EmbeddedMap` | Struct: `name`, `text`. |
| `kEmbeddedMaps[]`, `kEmbeddedMapCount` | Tabela gerada no build pelo CMake a partir de `maps/*.txt` (usada por `EmbeddedMapAdapter`). |

## Ferramentas de build (`tools/`)

Rodam no host durante o build.

| Ferramenta | `main()` faz |
|------------|--------------|
| `map_packer <pasta_maps> <saida.cpp>` | Converte todos os `.txt` da pasta em arrays de bytes (cada mapa termina com `'\0'`, sem literais longos de string) dentro de um `.cpp`. |
| `sprite_packer <pasta_assets> <saida.cpp>` | Converte todos os PNG da pasta em arrays RGBA8 dentro de um `.cpp`. |

## main (`main.cpp`)

`main()` é o *composition root*: escolhe os adapters concretos, carrega os mapas, cria o `Game` e monta `GraphicsThread`, `InputThread` e `GameThread` (descritas acima). Passo a passo em [[main]].

## Threads dos personagens (`threading/characters/`)

Ver [[EntityThread]], [[PlayerThread]] e [[GhostThread]] (com as 4 estratégias).
