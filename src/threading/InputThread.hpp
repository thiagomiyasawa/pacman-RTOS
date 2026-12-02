#pragma once
// Entrada do jogo: dona do InputManager, registra as ISRs e roda o "hardware" simulado.
//
// A entrada NAO e tarefa do escalonador: botoes e acelerometro sao INTERRUPCOES.
//   - Botoes: o adapter de entrada chama um callback no instante da pressao (como um pino EXTI) que apenas
//     aciona a linha; o despachante roda a ISR. Se o jogo esta rodando a ISR pausa; senao enfileira a acao.
//   - Acelerometro e fechar a janela nao tem interrupcao propria no PC: a thread HwSim varre o teclado e
//     aciona as linhas Accel/Quit. (Na Black Pill esta thread nao existe: o hardware dispara as linhas.)
#include <atomic>
#include <memory>

#include "adapters/SimInterruptAdapter.hpp"
#include "game/Game.hpp"
#include "input/InputManager.hpp"
#include "ports/IInputAdapter.hpp"
#include "ports/IThreadAdapter.hpp"
#include "threading/ActionQueue.hpp"

namespace pac {

/** Gerencia a entrada: inicializa o hardware, liga as ISRs e simula o acelerometro varrendo o teclado. */
class InputThread {
public:
    /**
     * Construtor: so guarda as dependencias; nada e iniciado antes de start().
     *
     * Parametro game: jogo a pausar/acordar (deve viver mais que esta classe).
     * Parametro actions: fila de eventos e direcao desejada alimentada pelas ISRs.
     * Parametro irq: interrupcoes simuladas (raise() e o lado do "hardware").
     * Parametro threads: adapter que cria a thread HwSim.
     * Parametro adapter: adapter de entrada (acelerometro + botoes); o InputManager assume a posse.
     */
    InputThread(Game& game, ActionQueue& actions, SimInterruptAdapter& irq, IThreadAdapter& threads,
                std::unique_ptr<IInputAdapter> adapter);

    /**
     * Inicializa a entrada, registra e habilita as ISRs, liga o callback dos botoes e cria a thread HwSim.
     *
     * Retorno: true se iniciou; false se o adapter de entrada falhou (nada foi registrado).
     */
    bool start();

    /** Espera a thread HwSim terminar (o jogo encerrou). Sem efeito se start() nao foi concluido. */
    void join();

private:
    /** Registra as ISRs (botoes A/B, Quit, acelerometro) e habilita as linhas. */
    void attachIsrs();
    /**
     * ISR comum dos botoes. Se o jogo esta rodando, pauseIfRunning() ja pausa e a ISR termina;
     * senao enfileira a acao e acorda a thread de UI.
     *
     * Parametro a: acao do botao pressionado.
     */
    void onButton(InputAction a);
    /**
     * Corpo da thread HwSim: enquanto o jogo roda, le as acoes do adapter a cada ~2 ms e as converte em
     * linhas de interrupcao (Quit, Accel). Ao sair, finaliza o adapter de entrada.
     */
    void hardwareLoop();

    Game& game_;
    ActionQueue& actions_;
    SimInterruptAdapter& irq_;
    IThreadAdapter& threads_;
    InputManager input_;
    std::atomic<int> sensorDir_{static_cast<int>(InputAction::Left)}; // "registrador" do acelerometro
    std::unique_ptr<IThread> thread_; // por ultimo
};

} // namespace pac
