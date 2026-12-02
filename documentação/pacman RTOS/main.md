# main.cpp

`main()` é o ponto de entrada do programa e o **composition root** do projeto: é o único lugar que conhece quais adapters concretos estão em uso e de onde vêm os mapas. Todo o restante do código depende apenas das interfaces (`ports/`), o que permite trocar a simulação em PC pelos adapters da Black Pill sem alterar a lógica do jogo.

## Visão geral

| Etapa | O que acontece |
|-------|----------------|
| 1 | Carrega e valida os mapas |
| 2 | Cria os adapters básicos (aleatório, threads, interrupções) |
| 3 | Cria a fila de ações e o objeto `Game` |
| 4 | Cria a thread gráfica e espera sua inicialização |
| 5 | Inicializa a entrada e registra as ISRs |
| 6 | Cria a thread `HwSim`, que simula o hardware |
| 7 | Cria a thread `Game` (UI) e aguarda o término de todas |

**Retorno:** `0` em execução normal; `1` se não houver mapas válidos ou se o sistema gráfico ou a entrada falharem ao iniciar.

---

## Processos

### 1. Carregamento dos mapas

Os mapas são texto puro, embutidos no executável ou lidos de arquivos `.txt`. A fonte é escolhida em `main()`, instanciando um adapter da porta `IMapAdapter`:

```c++
/* mapas pré-processados, compilados dentro do executável (gerados de maps/*.txt) */
pac::EmbeddedMapAdapter mapSource;

/* mapas lidos do disco: pastas e/ou arquivos .txt */
pac::FileMapAdapter mapSource({"maps"});
```

Em seguida, cada texto é convertido em um objeto [[Maze]] (formato e validação do mapa descritos na nota). Mapas inválidos são ignorados com um aviso, e o programa só termina com erro se nenhum mapa for válido:

```c++
std::vector<pac::Maze> mazes;
/* percorre todos os mapas retornados por mapSource.loadAll() */
for (const pac::MapSource& src : mapSource.loadAll()) {
    pac::Maze maze;
    std::string error;
    /* tenta converter o texto em um Maze: se der certo, guarda no vetor;
       caso contrário, avisa e ignora este mapa */
    if (maze.loadFromText(src.text, error)) {
        mazes.push_back(std::move(maze));
        std::printf("mapa carregado: %s\n", src.name.c_str());
    } else {
        std::fprintf(stderr, "Aviso - mapa ignorado: %s: %s\n", src.name.c_str(), error.c_str());
    }
}
/* sem nenhum mapa válido não há jogo */
if (mazes.empty()) {
    std::fprintf(stderr, "Erro: nenhum mapa valido encontrado (embutidos ou argumentos).\n");
    return 1;
}
```

A cada fase, um dos mapas carregados é sorteado.

### 2. Inicialização dos adapters básicos

O projeto foi desenvolvido em duas frentes paralelas (jogo e placa). Por isso, o hardware é simulado no PC por adapters de software. Para portar o jogo para a placa, basta trocá-los pelos adapters equivalentes da Black Pill:

```c++
// trocar por um adapter semeado por timer/ADC ao portar para a Black Pill
pac::StdRandomAdapter random;
// trocar por FreeRTOSThreadAdapter ao portar para a Black Pill
pac::SimThreadAdapter threads;
// trocar pelo adapter de EXTI da Black Pill
pac::SimInterruptAdapter irq(threads);
```

| Adapter | Porta | Função | Substituto na Black Pill |
|---------|-------|--------|--------------------------|
| `StdRandomAdapter` | `IRandomAdapter` | Números aleatórios (sorteio de mapa e comportamento dos fantasmas) | Adapter semeado por timer/ADC |
| `SimThreadAdapter` | `IThreadAdapter` | Threads, semáforos e escalonamento | `FreeRTOSThreadAdapter` |
| `SimInterruptAdapter` | `IInterruptAdapter` | Despacho de interrupções | Adapter de EXTI |

### 3. Fila de ações e objeto `Game`

O [[Game]] é o orquestrador do jogo: máquina de estados, fases, pontuação e colisões. Os mapas, a fonte de direção, o adapter de threads e o de aleatoriedade são entregues a ele aqui.

```c++
// ISRs de entrada -> thread de UI (botões) e -> Player (direção)
pac::ActionQueue actions(irq);

// cria o jogo; o Player lê a inclinação direto da fila, sem passar pelo Game
pac::Game game(std::move(mazes), &actions.direction(), threads, random);
```

A `ActionQueue` é a ponte entre as interrupções e o restante do sistema: os botões geram eventos para a thread de UI, e a inclinação do acelerômetro vai direto para o [[Player]] (via [[Utilitarios#DesiredDirection|DesiredDirection]]).

### 4. Organização das threads

Todas as threads são tarefas do escalonador do `IThreadAdapter` (a thread `Kernel` na simulação), que decide quando cada uma roda, de acordo com seu período e prioridade.

| Thread | Responsabilidade |
|--------|------------------|
| `Game` (UI) — [[Game]] | Menus, pausa, "pronto", morte, vitória e fim de jogo. **Dorme enquanto o jogo está rodando.** |
| `Player` e 4 fantasmas — [[Player]], [[Ghost]] | Criados pelo `Game`. Cada um anda no próprio período e aplica as regras do jogo. |
| `Graphics` | Dona da janela SDL. Coleta sozinha o mapa ([[SharedMaze]], via `game.map()`) e os quadros ([[GameState]], via `game.frames()`). |
| `HwSim` | Simula o hardware, lendo o teclado (existe só na simulação). |

> A entrada **não** é uma thread de software: botões e acelerômetro são **interrupções** (`IInterruptAdapter`).

### 5. Thread gráfica

O SDL exige que a janela seja criada e usada sempre na mesma thread. Por isso, toda a inicialização ocorre no primeiro ciclo da thread `Graphics`. Um semáforo (`gfxReady`) avisa a `main()` quando essa etapa termina, com sucesso ou não.

O corpo da thread é periódico, e o valor retornado é o próximo período em ms (`1` = roda de novo em 1 ms; `0` = encerra a thread).

```c++
auto gfxReady = threads.createSemaphore();
bool gfxOk = false;
std::unique_ptr<pac::GraphicsManager> gfx;

auto graphicsThread = threads.createPeriodicThread(
    {"Graphics", pac::prio::Graphics},
    [&]() -> std::uint32_t {
        // 1º ciclo: cria a janela e conecta as fontes de dados
        if (!gfx) {
            gfx = std::make_unique<pac::GraphicsManager>(
                std::make_unique<pac::SDL2GraphicsAdapter>());
            if (!gfx->init("Maze Chomper", winW, winH)) {
                std::fprintf(stderr, "Falha ao iniciar o sistema grafico.\n");
                gfx.reset();
                gfxReady->give();   // libera a main mesmo em caso de falha
                return 0;           // encerra a thread
            }
            if (!gfx->loadSprites())
                std::fprintf(stderr, "Aviso: alguns sprites nao foram carregados.\n");
            gfx->attachFrames(&game.frames());
            // o próprio gerenciador coleta o estado do mapa
            gfx->attachMap(&game.map());
            // e o de cada entidade (só ela escreve no seu)
            gfx->attachEntities(game.entityViews());
            gfxOk = true;
            gfxReady->give();
            return 1;
        }
        // ciclos seguintes: se o jogo terminou, destrói a janela e encerra
        if (!game.isRunning()) {
            gfx->shutdown();
            gfx.reset();
            return 0;
        }
        // caso contrário, processa eventos da janela e desenha o quadro
        gfx->pumpEvents();
        gfx->render();
        return 1;
    });

// espera a inicialização gráfica terminar; se falhou, aborta
gfxReady->take();
if (!gfxOk) {
    graphicsThread->join();
    return 1;
}
```

### 6. Inicialização da entrada

O `InputManager` encapsula o acelerômetro e os dois botões. Na simulação, eles são representados pelo teclado (`SDL2InputAdapter`):

```c++
pac::InputManager input(std::make_unique<pac::SDL2InputAdapter>());
if (!input.init()) {
    std::fprintf(stderr, "Falha ao iniciar a entrada.\n");
    game.requestQuit();        // pede para as demais threads encerrarem
    graphicsThread->join();
    return 1;
}
```

### 7. Rotinas de interrupção (ISRs)

As ISRs são curtas e **nunca bloqueiam**: apenas atualizam estado ou enfileiram uma ação e acordam a thread de UI.

**Botões A e B** compartilham a mesma rotina, `onButton`. Se o jogo está rodando, `pauseIfRunning()` já muda o estado para PAUSA e a ISR termina. Caso contrário, a ação vai para a fila e a UI é acordada para tratá-la.

```c++
auto onButton = [&](pac::InputAction a) {
    if (game.pauseIfRunning()) return;
    actions.push({a});
    game.wakeUi();
};
```

O acelerômetro é representado por um "registrador" atômico que guarda a última direção inclinada:

```c++
std::atomic<int> sensorDir{static_cast<int>(pac::InputAction::Left)};
```

O registro das ISRs no despachante de interrupções só associa a rotina e a prioridade: a linha só passa a disparar depois de `enable()`.

```c++
irq.attach(pac::Irq::ButtonA, pac::irqprio::Button, [&] { onButton(pac::InputAction::ButtonA); });
irq.attach(pac::Irq::ButtonB, pac::irqprio::Button, [&] { onButton(pac::InputAction::ButtonB); });
irq.attach(pac::Irq::Quit, pac::irqprio::Quit, [&] {
    actions.push({pac::InputAction::Quit});
    game.wakeUi();   // a UI pode estar dormindo (jogo rodando)
});
irq.attach(pac::Irq::Accel, pac::irqprio::Accel,
           [&] { actions.push({static_cast<pac::InputAction>(sensorDir.load())}); });

irq.enable(pac::Irq::ButtonA);
irq.enable(pac::Irq::ButtonB);
irq.enable(pac::Irq::Quit);
irq.enable(pac::Irq::Accel);
```

| Linha | Efeito |
|-------|--------|
| `ButtonA` / `ButtonB` | Delegam a `onButton` com a ação correspondente |
| `Quit` | Enfileira a ação `Quit` e acorda a UI |
| `Accel` | Lê `sensorDir` e enfileira a direção para o `Player` consumir |

Os botões geram interrupção **no instante da pressão** (como uma EXTI). O adapter de entrada chama o callback abaixo no contexto do "hardware"; ele só aciona a linha, e o despachante executa a ISR registrada:

```c++
input.onButton([&](pac::Button b) {
    irq.raise(b == pac::Button::A ? pac::Irq::ButtonA : pac::Irq::ButtonB);
});
```

### 8. Thread `HwSim` (hardware simulado)

Esta thread existe só na simulação. Ela varre apenas o que não tem interrupção própria no PC: a inclinação (acelerômetro) e o fechamento da janela. Tem laço próprio (não é periódica) e, enquanto o jogo roda, lê as ações do adapter de entrada a cada ~2 ms e as converte em linhas de interrupção:

- `Quit` → `Irq::Quit`
- direções → atualiza `sensorDir` e levanta `Irq::Accel`
- botões → ignorados aqui, pois já são tratados por `onButton`

Ao sair do laço, a thread finaliza o adapter de entrada.

```c++
auto hardwareSim = threads.createThread({"HwSim", 0}, [&] {
    while (game.isRunning()) {
        for (pac::InputAction a : input.poll()) {
            switch (a) {
                case pac::InputAction::ButtonA: // botões chegam por interrupção (onButton)
                case pac::InputAction::ButtonB: break;
                case pac::InputAction::Quit: irq.raise(pac::Irq::Quit); break;
                default: // inclinação: guarda no "registrador" e aciona a linha do acelerômetro
                    sensorDir = static_cast<int>(a);
                    irq.raise(pac::Irq::Accel);
                    break;
            }
        }
        threads.sleepMs(2);
    }
    input.shutdown();
});
```

### 9. Thread `Game` (UI)

Gerencia as telas (estados e transições em [[Game#Máquina de estados|Game]]). A cada ativação, trata as ações enfileiradas pelas ISRs, atualiza o estado e o confirma (`commit`). O valor retornado é o próximo período em ms:

| Retorno | Significado |
|---------|-------------|
| `0` | Encerra a thread (o jogo terminou) |
| `kSleepUntilWoken` | Dorme até alguém chamar `wakeUi()` (jogo rodando) |
| `game.tickMs()` | Período de atualização dos menus e telas |

```c++
auto gameThread = threads.createPeriodicThread(
    {"Game", pac::prio::Game},
    [&]() -> std::uint32_t {
        if (!game.isRunning()) return 0;
        // ações enfileiradas pelas ISRs
        for (pac::InputAction a : actions.drainEvents()) game.handleInput(a);
        game.update();
        game.commit();
        if (!game.isRunning()) return 0;
        return game.playing() ? pac::kSleepUntilWoken : game.tickMs();
    });
// permite que ISRs e entidades acordem a UI
game.setUiThread(gameThread.get());
```

### 10. Encerramento

A `main()` aguarda o término de todas as threads antes de retornar:

```c++
gameThread->join();
hardwareSim->join();
graphicsThread->join();
return 0;
```

Quando o jogo termina (`game.isRunning()` passa a ser falso), cada thread percebe isso no próprio ciclo e encerra sozinha: a `Graphics` destrói a janela e a `HwSim` finaliza a entrada.

---

## Veja também

Documentação da pasta `game`: [[jogo]] (índice), [[Game]], [[Entity]], [[Player]], [[Ghost]], [[Maze]], [[SharedMaze]], [[GameState]] e [[Utilitarios]].
