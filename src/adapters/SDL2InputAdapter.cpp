#include "adapters/SDL2InputAdapter.hpp"

#include <SDL.h>

namespace pac {

InputSnapshot SDL2InputAdapter::poll() {
    InputSnapshot in;

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            in.quit = true;
        } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            switch (e.key.keysym.sym) {
                case SDLK_z: in.buttonA = true; break;
                case SDLK_x: in.buttonB = true; break;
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
