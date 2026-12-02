#include "input/InputManager.hpp"

#include <cmath>

namespace pac {

// Guarda o adapter e a zona morta.
InputManager::InputManager(std::unique_ptr<IInputAdapter> port, float deadzone)
    : port_(std::move(port)), deadzone_(deadzone) {}

// Inicializa o adapter, se existir.
bool InputManager::init() { return port_ && port_->initialize(); }

// Encerra o adapter, se existir.
void InputManager::shutdown() {
    if (port_) port_->shutdown();
}

// Repassa o callback ao adapter, se existir.
void InputManager::onButton(ButtonCallback cb) {
    if (port_) port_->setButtonCallback(std::move(cb));
}

// Converte o snapshot do adapter em acoes (ver declaracao).
std::vector<InputAction> InputManager::poll() {
    std::vector<InputAction> actions;
    const InputSnapshot s = port_->poll();

    if (s.quit) actions.push_back(InputAction::Quit);
    if (s.buttonA) actions.push_back(InputAction::ButtonA);
    if (s.buttonB) actions.push_back(InputAction::ButtonB);

    // inclinacao -> direcao: vale o eixo dominante, desde que passe da zona morta
    const float ax = std::fabs(s.tiltX), ay = std::fabs(s.tiltY);
    if (ax >= deadzone_ || ay >= deadzone_) {
        if (ax >= ay) actions.push_back(s.tiltX < 0 ? InputAction::Left : InputAction::Right);
        else actions.push_back(s.tiltY < 0 ? InputAction::Up : InputAction::Down);
    }
    return actions;
}

} // namespace pac
