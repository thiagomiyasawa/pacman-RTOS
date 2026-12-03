# Screen (`Screen.hpp` / `Screen.cpp`)

Agrupa a **mudança e o controle das telas** do jogo. É um membro do [[Game]] (`screen_`).

Responsabilidades:

- a **tela atual** (`GamePhase`: `Menu`, `Ready`, `Playing`, `Dying`, `Won`, `Paused`, `GameOver`) e as transições entre elas;
- o **menu principal** e o **menu de pausa** (seleção e tela de controles);
- o **temporizador** das telas transitórias (pronto, morte, vitória) e a animação do menu;
- a **pausa pedida pela ISR** dos botões.

A `Screen` **não conhece pontos, vidas nem fase**. Quando uma entrada precisa de algo disso (novo jogo, sair), ela devolve um `ScreenAction` e o `Game` decide o que fazer.

```c++
enum class ScreenAction { None, NewGame, Quit };
```

## Estado e concorrência

| Membro | Tipo | Por que |
|--------|------|---------|
| `phase_` | `std::atomic<GamePhase>` | A ISR dos botões lê a tela e, se o jogo roda, muda para `Paused` |
| `phaseBeforePause_` | `std::atomic<GamePhase>` | Tela a que o `resume()` volta (`Ready` ou `Playing`) |
| `pauseMenuStale_` | `std::atomic<bool>` | A ISR pausou: a thread do jogo zera o menu de pausa depois |
| `menu_`, `pauseMenu_` | `Menu` | PLAY / CONTROLS / QUIT e RESUME / RESTART / MAIN MENU / QUIT |
| `showControls_`, `menuTick_`, `timer_` | simples | Só a thread de UI (com `rules_` travado) mexe |

Não há mutex próprio: o `Game` chama a `Screen` com `rules_` travado, exceto `phase()`, `is()`, `goTo()` e `pauseIfRunning()`, que são atômicos e seguros de qualquer thread.

## Tela atual

| Método | O que faz |
|--------|-----------|
| `phase()` / `is(p)` | Lê a tela atual (seguro de qualquer thread/ISR) |
| `set(p)` | Muda para `p` sem condição |
| `goTo(from, to)` | Transição atômica (*compare-exchange*): só ocorre se a tela ainda for `from`. Retorna `true` se ocorreu. Protege contra a ISR de pausa no meio de uma transição |
| `openMenu()` | Zera a seleção e a tela de controles e vai para `Menu` |
| `openPause()` | Zera o menu de pausa, guarda `Ready`/`Playing` e vai para `Paused` |
| `resume()` | Sai da pausa voltando à tela anterior |

## Entrada nos menus

| Método | Botão A | Botão B |
|--------|---------|---------|
| `handleMenuInput(a)` | Avança a seleção | PLAY → `NewGame`; CONTROLS → mostra controles; QUIT → `Quit` |
| (tela de controles) | Volta | Volta |
| `handlePauseInput(a)` | Avança a seleção | RESUME → `resume()`; RESTART → `NewGame`; MAIN MENU → `openMenu()`; QUIT → `Quit` |

A inclinação não faz nada nos menus.

## Pausa pela ISR

- `pauseIfRunning()` (**contexto de ISR**): se a tela é `Playing` ou `Ready`, guarda-a em `phaseBeforePause_`, marca `pauseMenuStale_` e tenta `compare_exchange_strong` para `Paused`. Retorna `true` se pausou. Não bloqueia nem aloca. Quem acorda a UI é o `Game::pauseIfRunning`.
- `applyPendingPause()`: na thread do jogo, se `pauseMenuStale_` estava marcado, zera o menu de pausa (nunca na ISR). O `Game` chama no início de `handleInput`, `update`, `commit` e `commitLocked`.

## Temporizador e animação

| Método | O que faz |
|--------|-----------|
| `setTimer(ticks)` | Define a duração da tela transitória, em passos de UI |
| `timer()` | Passos restantes |
| `tickTimer()` | Avança um passo; `true` se expirou |
| `tickMenu()` | Avança a animação do menu principal (`menuTick()`) |

Durações usadas pelo `Game`: `Ready` 16 passos, `Dying` 24 (`kDeathTicks`), `Won` 20 (definido em `EntityThread::cycle`).

## Leitura para o desenho

`menu()`, `pauseMenu()`, `showControls()` e `menuTick()` são lidos pelo `Game::buildState` para montar o estado publicado.

Ver também: [[jogo]], [[Game]], [[GameState]], [[Utilitarios]].
