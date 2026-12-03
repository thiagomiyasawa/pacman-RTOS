#pragma once
// Estado visual de UMA entidade como recurso compartilhado.
//   - Escreve:  somente a propria entidade (write() e privado e so EntityThread e friend).
//   - Le:       o GraphicsManager (como IDrawable), de qualquer thread.
// Cada entidade tem o seu: a gerencia grafica coleta cada personagem direto da fonte, sem depender do
// quadro do Game. O valor e uma copia (DrawInfo) tirada sob o mutex: quem le nunca ve a entidade pela metade.
#include <memory>
#include <mutex>

#include "graphics/Scene.hpp"
#include "ports/IThreadAdapter.hpp"

namespace pac {

class EntityThread;

/** Estado visual (DrawInfo) de uma entidade, protegido por mutex; escrito so pelo personagem (EntityThread) e lido por qualquer thread. */
class SharedEntityState final : public IDrawable {
public:
    /**
     * Construtor: cria o mutex que protege o estado.
     *
     * Parametro threads: adapter de threads usado para criar o mutex.
     */
    explicit SharedEntityState(IThreadAdapter& threads) : mutex_(threads.createMutex()) {}

    /**
     * Qualquer thread pode ler.
     *
     * Retorno: copia do estado visual, tirada sob o mutex (nunca vem pela metade).
     */
    DrawInfo drawInfo() const override {
        std::lock_guard<IMutex> lk(*mutex_);
        return info_;
    }

private:
    friend class EntityThread; // unico escritor
    /**
     * Substitui o estado visual sob o mutex (so EntityThread chama).
     *
     * Parametro d: novo estado visual.
     */
    void write(const DrawInfo& d) {
        std::lock_guard<IMutex> lk(*mutex_);
        info_ = d;
    }

    mutable std::unique_ptr<IMutex> mutex_;
    DrawInfo info_{};
};

} // namespace pac
