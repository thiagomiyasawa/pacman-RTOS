#include "threading/InputThread.hpp"

#include <cstdio>

#include "threading/Priorities.hpp"

namespace pac {

InputThread::InputThread(Game& game, ActionQueue& actions, SimInterruptAdapter& irq, IThreadAdapter& threads,
                         std::unique_ptr<IInputAdapter> adapter)
    : game_(game), actions_(actions), irq_(irq), threads_(threads), input_(std::move(adapter)) {}

bool InputThread::start() {
    if (!input_.init()) {
        std::fprintf(stderr, "Falha ao iniciar a entrada.\n");
        return false;
    }
    attachIsrs();
    // Botoes: interrupcao no INSTANTE da pressao (EXTI). O callback so aciona a linha; o despachante roda a ISR.
    input_.onButton([this](Button b) { irq_.raise(b == Button::A ? Irq::ButtonA : Irq::ButtonB); });
    thread_ = threads_.createThread({"HwSim", prio::Input}, [this] { hardwareLoop(); });
    return true;
}

void InputThread::join() {
    if (thread_) thread_->join();
}

// attach so associa a rotina e a prioridade; a linha so dispara depois de enable().
void InputThread::attachIsrs() {
    irq_.attach(Irq::ButtonA, irqprio::Button, [this] { onButton(InputAction::ButtonA); });
    irq_.attach(Irq::ButtonB, irqprio::Button, [this] { onButton(InputAction::ButtonB); });
    irq_.attach(Irq::Quit, irqprio::Quit, [this] {
        actions_.push({InputAction::Quit});
        game_.wakeUi(); // a UI pode estar dormindo (jogo rodando)
    });
    irq_.attach(Irq::Accel, irqprio::Accel,
                [this] { actions_.push({static_cast<InputAction>(sensorDir_.load())}); }); // le o sensor
    irq_.enable(Irq::ButtonA);
    irq_.enable(Irq::ButtonB);
    irq_.enable(Irq::Quit);
    irq_.enable(Irq::Accel);
}

// ISR dos botoes: curta e sem bloquear.
void InputThread::onButton(InputAction a) {
    if (game_.pauseIfRunning()) return;
    actions_.push({a});
    game_.wakeUi();
}

// "Hardware" simulado: varre so o que nao tem interrupcao propria (inclinacao e fechar a janela).
void InputThread::hardwareLoop() {
    while (game_.isRunning()) {
        for (InputAction a : input_.poll()) {
            switch (a) {
                case InputAction::ButtonA: // botoes chegam por interrupcao (onButton), nao por aqui
                case InputAction::ButtonB: break;
                case InputAction::Quit: irq_.raise(Irq::Quit); break;
                default: // inclinacao: guarda no "registrador" e aciona a linha do acelerometro
                    sensorDir_ = static_cast<int>(a);
                    irq_.raise(Irq::Accel);
                    break;
            }
        }
        threads_.sleepMs(2);
    }
    input_.shutdown();
}

} // namespace pac
