# Referência: adapters (implementações)

Voltar: [[Referência de funções]]. Contratos implementados em [[Ref - Ports]].

Métodos que apenas implementam a interface têm a mesma semântica descrita na port; aqui fica o que é específico de cada adapter.

## SDL2GraphicsAdapter — `IGraphicsAdapter` com SDL2 (PC)

Dono da janela, do renderer e das texturas.

| Função | Específico desta implementação |
|--------|--------------------------------|
| construtor / `~SDL2GraphicsAdapter()` | O construtor não abre janela; o destrutor chama `shutdown()`. |
| `initialize` | Inicia o vídeo do SDL, cria a janela centralizada e o renderer (acelerado com vsync; fallback para software). Erros vão para stderr. |
| `shutdown` | Destrói texturas, renderer e janela. Idempotente. |
| `pumpEvents` | `SDL_PumpEvents`. |
| `clear`, `present` | Limpa e apresenta o quadro. |
| `fillRect`, `fillTriangle` | Retângulo e triângulo (`SDL_RenderGeometry` no triângulo). |
| `fillCircle` | Aproximado por linhas horizontais de 1 pixel. |
| `createTexture` | Textura com filtro *nearest* e blend alpha. `-1` se não há renderer, `rgba` é nulo ou a criação falha. |
| `drawTexture` | Escala para `w x h` e rotaciona em torno do centro; ids inválidos são ignorados. |
| `ticksMs`, `delayMs` | `SDL_GetTicks`, `SDL_Delay`. |
| `setColor(c)` *(private)* | Define a cor de desenho do renderer. |

## SDL2InputAdapter — `IInputAdapter` com teclado (PC)

Simula o acelerômetro e os botões: setas/WASD = inclinação, **Z** = botão A, **X** = botão B, Esc/fechar janela = sair.

| Função | Específico desta implementação |
|--------|--------------------------------|
| `initialize` | Nada a fazer (o SDL é iniciado pelo adapter gráfico); sempre `true`. |
| `poll` | Esvazia a fila de eventos do SDL e lê o teclado; Z/X só aparecem aqui se não houver callback. |
| `setButtonCallback` | Usa `SDL_AddEventWatch`: o callback é chamado assim que o evento de tecla nasce, como um pino EXTI. |
| `shutdown` | Remove o watch e volta ao modo varredura. |
| `onEvent(self, e)` *(private, static)* | Filtro de eventos que simula a interrupção dos botões; nunca descarta o evento. |

## SimThreadAdapter — `IThreadAdapter` para PC

`std::thread` + `std::mutex` + uma thread **Kernel** que simula o escalonador do RTOS numa única CPU: entre as tarefas com prazo vencido, roda a de maior prioridade (empate: a que rodou há mais tempo) até o fim do ciclo; só então escolhe a próxima.

| Função | Específico desta implementação |
|--------|--------------------------------|
| `SimThreadAdapter()` / `~SimThreadAdapter()` | Cria e inicia / encerra a thread do Kernel. |
| `createThread` | `std::thread` fora do Kernel (hardware simulado); `spec` é ignorado. |
| `createPeriodicThread` | Registra a tarefa no Kernel e cria a thread que executa os ciclos quando ele mandar. |
| `createMutex` | Mutex sobre `std::mutex`. |
| `createSemaphore` | Semáforo sobre mutex + variável de condição. |
| `sleepMs` | `std::this_thread::sleep_for`. |
| `nowUs` | `std::chrono::steady_clock` em microssegundos. |
| `Kernel` *(classe interna, no .cpp)* | O escalonador simulado: prioridades, prazos absolutos e sono até `wake()`. |

## SimInterruptAdapter — `IInterruptAdapter` para PC

Uma thread dedicada (o "NVIC") despacha as ISRs pendentes, da maior prioridade para a menor, sempre fora de seção crítica. Pendências da mesma linha se fundem.

| Função | Específico desta implementação |
|--------|--------------------------------|
| `SimInterruptAdapter(threads)` / `~SimInterruptAdapter()` | Cria mutexes, semáforo e a thread despachante / para os timers e encerra a thread. |
| `raise(irq)` | **Só existe na simulação.** Lado do "hardware": marca a linha como pendente (de qualquer thread). Se mascarada ou sem handler, o evento se perde. |
| `attach`, `enable`, `disable` | Configuram handler, prioridade e máscara da linha; `disable` descarta pendência. |
| `startTimer(irq, periodUs)` | Thread de timer que chama `raise(irq)` a cada período (mínimo 1 ms) e habilita a linha. Ignora se já roda. |
| `stopTimer(irq)` | Para o timer e espera a thread terminar. |
| `enterCritical`, `exitCritical` | Seção crítica aninhável por thread: segura o despacho de ISRs; dentro de ISR não faz nada. |
| `inIsr()` | `true` se a thread atual é o despachante executando uma ISR. |
| `dispatchLoop()` *(private)* | Corpo da thread NVIC: espera o semáforo e executa as ISRs pendentes por prioridade. |

## FreeRTOSThreadAdapter — `IThreadAdapter` para a Black Pill (esqueleto)

Não testado e fora do build do PC. Usa o escalonador do próprio FreeRTOS.

| Função | Específico desta implementação |
|--------|--------------------------------|
| `createThread` | `xTaskCreate` com o corpo informado. |
| `createPeriodicThread` | Laço que dorme até o prazo absoluto (ou notificação) com `ulTaskNotifyTake`; atraso: roda já. |
| `createMutex` / `createSemaphore` | Classes internas `Mutex` (`xSemaphoreCreateMutex`) e `Semaphore` (`xSemaphoreCreateCounting`, `giveFromIsr` com `portYIELD_FROM_ISR`). |
| `sleepMs` | `vTaskDelay`. |
| `nowUs` | Derivado do tick do FreeRTOS. |
| `Task::wake()` | Notificação de tarefa (variante de ISR quando dentro de interrupção). |
| `Task::join()` | Espera o semáforo binário `done_`. |
| `Task::entry(self)` *(private, static)* | Ponto de entrada: roda o corpo, sinaliza `done_` e a tarefa se auto-deleta. |

## Mapas

| Classe | Função | Para que serve |
|--------|--------|----------------|
| `EmbeddedMapAdapter` | `loadAll()` | Copia os mapas da tabela `kEmbeddedMaps` (gerada no build por `map_packer`), em ordem alfabética. Serve também para a placa, sem sistema de arquivos. |
| `FileMapAdapter` | `FileMapAdapter(paths)` | Recebe arquivos (usados direto) e/ou pastas (todos os `.txt`, não recursivo, em ordem alfabética). |
| | `loadAll()` | Lê cada arquivo; os que não abrem geram aviso em stderr e são ignorados. |

## Aleatório

| Classe | Função | Para que serve |
|--------|--------|----------------|
| `StdRandom` | `next()` | Próximo número do `std::mt19937` próprio (sem mutex). |
| `StdRandomAdapter` | `create()` | Novo `StdRandom` semeado por `std::random_device`. |
| `XorShiftRandom` *(Black Pill)* | `next()` | xorshift32: rápido, sem alocação, 4 bytes de estado. A semente 0 vira 1. |
| `BlackPillRandomAdapter` *(esqueleto)* | construtor | Liga o contador de ciclos `DWT->CYCCNT` (fonte de semente). O F411 não tem RNG de hardware. |
| | `addEntropy(value)` | Acrescenta entropia à semente; seguro de ISR (chamar no 1º aperto de botão, ADC solto etc.). |
| | `create()` | Novo `XorShiftRandom` semeado por entropia + ciclos + contador de criações (sementes sempre diferentes). |
| | `mix(h)` *(private, static)* | Embaralha bits (finalizador do murmurhash3). |
