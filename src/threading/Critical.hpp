#pragma once
// RAII de secao critica: interrupcoes mascaradas enquanto viver. Use para dados compartilhados com ISRs.
#include "ports/IInterruptAdapter.hpp"

namespace pac {

class CriticalSection {
public:
    explicit CriticalSection(IInterruptAdapter& irq) : irq_(irq) { irq_.enterCritical(); }
    ~CriticalSection() { irq_.exitCritical(); }
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    IInterruptAdapter& irq_;
};

} // namespace pac
