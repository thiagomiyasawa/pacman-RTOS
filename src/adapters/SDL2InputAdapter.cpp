#include "adapters/SDL2InputAdapter.hpp"

#include <SDL.h>

namespace pac {

/**
 * Trata um evento de tecla no contexto de "hardware": para Z/X sem repeticao, chama o callback
 * com Button::A/B.
 * Parametro self: SDL2InputAdapter registrado. Parametro e: evento SDL.
 * Retorno: 0 (evento mantido na fila).
 */
// Contexto de "hardware": roda quando o SDL posta o evento, nao no poll().
int SDL2InputAdapter::onEvent(void* self, SDL_Event* e) {
    auto* a = static_cast<SDL2InputAdapter*>(self);
    if (e->type == SDL_KEYDOWN && !e->key.repeat && a->callback_) {
        if (e->key.keysym.sym == SDLK_z) a->callback_(Button::A);
        else if (e->key.keysym.sym == SDLK_x) a->callback_(Button::B);
    }
    return 0;
}

/**
 * Troca o callback dos botoes: remove o watch anterior (se houver) e, se cb nao for vazio, registra
 * o novo e passa para o modo por interrupcao.
 * Parametro cb: nova rotina; vazia volta ao modo por varredura.
 */
void SDL2InputAdapter::setButtonCallback(ButtonCallback cb) {
    if (watching_) {
        SDL_DelEventWatch(&SDL2InputAdapter::onEvent, this);
        watching_ = false;
    }
    interrupt_ = false;
    callback_ = std::move(cb);
    if (callback_) {
        SDL_AddEventWatch(&SDL2InputAdapter::onEvent, this);
        watching_ = true;
        interrupt_ = true;
    }
}

/** Remove o watch de eventos e desliga o modo por interrupcao. */
void SDL2InputAdapter::shutdown() {
    if (watching_) {
        SDL_DelEventWatch(&SDL2InputAdapter::onEvent, this);
        watching_ = false;
    }
    interrupt_ = false;
}

/**
 * Le a fila de eventos (quit, botoes por varredura) e o teclado (inclinacao maxima -1/+1 por eixo).
 * Retorno: InputSnapshot atual.
 */
InputSnapshot SDL2InputAdapter::poll() {
    InputSnapshot in;

    // Roda na thread de entrada: quem bombeia os eventos e a thread grafica (dona da janela);
    // aqui so retiramos da fila (PeepEvents nao bombeia).
    SDL_Event e;
    while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT) > 0) {
        if (e.type == SDL_QUIT) {
            in.quit = true;
        } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            switch (e.key.keysym.sym) {
                case SDLK_z: in.buttonA = !interrupt_; break; // com interrupcao, o botao ja foi tratado no callback
                case SDLK_x: in.buttonB = !interrupt_; break;
                case SDLK_ESCAPE: in.quit = true; break;
                default: break;
            }
        }
    }

    // "acelerometro" simulado: teclas seguradas viram inclinacao maxima
    const Uint8* k = SDL_GetKeyboardState(nullptr);
    if (k[SDL_SCANCODE_LEFT] || k[SDL_SCANCODE_A]) in.tiltX -= 1.0f;
    if (k[SDL_SCANCODE_RIGHT] || k[SDL_SCANCODE_D]) in.tiltX += 1.0f;
    if (k[SDL_SCANCODE_UP] || k[SDL_SCANCODE_W]) in.tiltY -= 1.0f;
    if (k[SDL_SCANCODE_DOWN] || k[SDL_SCANCODE_S]) in.tiltY += 1.0f;
    return in;
}

} // namespace pac
