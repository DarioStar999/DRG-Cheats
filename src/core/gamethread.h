#pragma once
// Esegue una funzione sul game thread, come faceva gameThread.py: aspetta che il thread sia nel
// message pump, lo devia su un piccolo stub che salva i registri, chiama e torna dov'era.
#include <functional>
#include <vector>

#include "process.h"

class GameThread {
public:
    explicit GameThread(const Process& p) : p_(p) {}
    ~GameThread() { close(); }

    struct Call { u64 target; std::vector<u64> args; };  // fino a 4 argomenti interi/puntatore
    // Esegue le chiamate in sequenza nello stesso frame; restituisce rax dell'ultima.
    // Lancia MemError se il thread non e' disponibile.
    u64 run(const std::vector<Call>& calls, u32 timeoutMs = 6000);
    u64 call(u64 target, const std::vector<u64>& args) { return run({{target, args}}); }
    static constexpr size_t kMaxCalls = 60;
    void close();

    // Pagina dati nel processo di gioco, per i parametri di ProcessEvent.
    u64 paramBuffer();
    static constexpr size_t kParamBytes = 0x1000;

    std::function<void()> onWait;  // chiamata durante le attese, per non fermare i freeze

private:
    void attach();
    bool idleAt(u64 rip) const;

    const Process& p_;
    HANDLE thread_ = nullptr;
    u64 cave_ = 0;
    bool pending_ = false;  // uno stub partito e non ancora finito occupa la cave
    std::vector<std::pair<u64, u64>> idle_;
};
