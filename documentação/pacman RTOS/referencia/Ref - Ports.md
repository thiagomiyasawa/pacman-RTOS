# Referência: ports (interfaces)

Voltar: [[Referência de funções]]. Implementações concretas em [[Ref - Adapters]].

As *ports* são os contratos que isolam o jogo do hardware, do SO e das bibliotecas. O jogo só conhece estas interfaces.

## IGraphicsAdapter (`ports/IGraphicsAdapter.hpp`)

Saída gráfica 2D. Tipos auxiliares: `Color` (RGBA 8 bits), `Point`, `TextureId` (-1 = inválido).

| Função | Para que serve |
|--------|----------------|
| `initialize(title, width, height)` | Cria a janela e o contexto de desenho. `true` se teve sucesso. |
| `shutdown()` | Libera texturas, contexto e janela (pode ser chamada mais de uma vez). |
| `pumpEvents()` | Processa eventos da janela; deve rodar na mesma thread que criou a janela. Padrão: nada. |
| `clear(color)` | Preenche o quadro com uma cor. |
| `present()` | Exibe o quadro desenhado desde o último `clear()`. |
| `fillRect(x, y, w, h, color)` | Retângulo preenchido. |
| `fillCircle(cx, cy, radius, color)` | Círculo preenchido. |
| `fillTriangle(a, b, c, color)` | Triângulo preenchido. |
| `createTexture(w, h, rgba)` | Cria textura a partir de pixels RGBA8 (o adapter copia). Devolve o id ou -1. |
| `drawTexture(id, x, y, w, h, angleDeg)` | Desenha a textura escalada, com rotação opcional em torno do centro. |
| `ticksMs()` | Milissegundos desde a inicialização da biblioteca gráfica. |
| `delayMs(ms)` | Bloqueia a thread atual. |

## IInputAdapter (`ports/IInputAdapter.hpp`)

Entrada: acelerômetro (inclinação) + botões A/B. Tipos: `Button`, `ButtonCallback`, `InputSnapshot` (`tiltX`, `tiltY`, `buttonA`, `buttonB`, `quit`).

| Função | Para que serve |
|--------|----------------|
| `initialize()` | Prepara a fonte de entrada. |
| `poll()` | Lê o estado atual: inclinação, botões pressionados desde o último poll (só no modo varredura) e pedido de saída. |
| `setButtonCallback(cb)` | Registra a "interrupção" dos botões. Com callback, os botões deixam de aparecer em `poll()`; callback vazio volta ao modo varredura. |
| `shutdown()` | Libera recursos e remove o callback. |

## IInterruptAdapter (`ports/IInterruptAdapter.hpp`)

Interrupções, timers de hardware e seção crítica. Linhas (`Irq`): `Timer`, `ButtonA`, `ButtonB`, `Accel`, `Quit`. Regras de ISR: curta, sem bloqueio, sem alocação.

| Função | Para que serve |
|--------|----------------|
| `attach(irq, priority, handler)` | Associa uma ISR e uma prioridade a uma linha. |
| `enable(irq)` | Habilita (desmascara) a linha. |
| `disable(irq)` | Desabilita a linha; eventos pendentes são descartados. |
| `startTimer(irq, periodUs)` | Inicia um timer de hardware que dispara a linha periodicamente. |
| `stopTimer(irq)` | Para o timer da linha. |
| `enterCritical()` | Entra em seção crítica (nenhuma ISR roda); aninhável. |
| `exitCritical()` | Sai da seção crítica (uma chamada por entrada). |
| `inIsr()` | `true` se a thread atual está dentro de uma ISR. |

## IMapAdapter (`ports/IMapAdapter.hpp`)

Fonte do **texto** dos mapas (arquivo, flash, SD...). Quem interpreta e valida é `Maze::loadFromText`. Tipo: `MapSource` (`name`, `text`).

| Função | Para que serve |
|--------|----------------|
| `loadAll()` | Coleta todos os mapas da fonte, em ordem determinística. Itens ilegíveis são ignorados com aviso. |

## IRandomAdapter e IRandom (`ports/IRandomAdapter.hpp`)

O adapter é uma **fábrica**: cada tarefa que sorteia (o `Game`, cada fantasma) pede o seu gerador.

| Item | Função | Para que serve |
|------|--------|----------------|
| `IRandom` | `next()` | Próximo número pseudoaleatório de 32 bits. |
| | `range(lo, hi)` | Inteiro em `[lo, hi]`; se `hi <= lo` devolve `lo`. |
| `IRandomAdapter` | `create()` | Cria um gerador novo com semente própria; quem recebe é o dono. |

## IThreadAdapter (`ports/IThreadAdapter.hpp`)

Concorrência e relógio da plataforma. O jogo nunca usa `std::thread`/`std::mutex` direto. Tipos: `ThreadSpec` (nome, prioridade), `kSleepUntilWoken`.

| Item | Função | Para que serve |
|------|--------|----------------|
| `IThread` | `join()` | Espera o corpo da thread terminar. |
| | `wake()` | Acorda uma tarefa periódica que dorme (`kSleepUntilWoken`); seguro de ISR. |
| `IMutex` | `lock()`, `unlock()` | Exclusão mútua (compatível com `std::lock_guard`). |
| `ISemaphore` | `give()` | Incrementa e acorda um esperador. |
| | `giveFromIsr()` | Igual a `give()`, seguro para ISR. |
| | `take()` | Bloqueia até o contador ser maior que zero e o decrementa. |
| `IThreadAdapter` | `createThread(spec, body)` | Thread simples (hardware simulado, despachante de ISRs): roda o corpo até o fim. |
| | `createPeriodicThread(spec, cycle)` | Tarefa periódica gerida pelo **escalonador**: chama `cycle` repetidamente; o retorno é o tempo até o próximo ciclo (0 = encerrar, `kSleepUntilWoken` = dormir até `wake()`). |
| | `createMutex()` | Novo mutex. |
| | `createSemaphore()` | Novo semáforo contador (valor 0). |
| | `sleepMs(ms)` | Bloqueia a thread atual. |
| | `nowUs()` | Relógio monotônico em microssegundos. |
