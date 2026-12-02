#pragma once
// RAII de secao critica: interrupcoes mascaradas enquanto viver. Use para dados compartilhados com ISRs.
#include "ports/IInterruptAdapter.hpp"

namespace pac {

/** Guarda RAII: mascara interrupcoes na construcao e as libera na destruicao. */
class CriticalSection {
public:
    /**
     * Entra na secao critica (mascara interrupcoes).
     *
     * Parametro irq: adapter de interrupcoes que implementa enterCritical/exitCritical.
     */
    explicit CriticalSection(IInterruptAdapter& irq) : irq_(irq) { irq_.enterCritical(); }
    /** Sai da secao critica (reabilita interrupcoes). */
    ~CriticalSection() { irq_.exitCritical(); }
    /** Copia proibida (a secao critica nao pode ser duplicada). */
    CriticalSection(const CriticalSection&) = delete;
    /** Atribuicao por copia proibida. */
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    IInterruptAdapter& irq_;
};

} // namespace pac
