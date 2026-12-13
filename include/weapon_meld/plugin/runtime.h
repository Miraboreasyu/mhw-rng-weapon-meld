#pragma once
#include "weapon_meld/rng/rule_state.h"

namespace wm {
// The ABI owns one runtime for the DLL lifetime. MIRA passes its address to each registration.
struct Runtime {
    const MhwRngHostApi* host = nullptr;
    bool hasNameLayout = false;
    rule::RuleBook rules;

    int engineMode() const noexcept {
        return host && host->GetEngineMode ? int(host->GetEngineMode()) : -1;
    }
};

void __fastcall beforeDraw(const MhwRngDrawContext*, MhwRngHookDecision*, void*);
void __fastcall afterDraw(const MhwRngDrawContext*, MhwRngHookDecision*, void*);
void __fastcall observeDraw(const MhwRngDrawContext*, void*);
void __fastcall onLifecycle(const MhwRngEventInfo*, void*);
void __fastcall onCommand(int, const char* const*, const char*, void*);
void __fastcall completeCommand(const char*, int, const char* const*, const char*,
                                MhwRngCompletionSinkFn, void*, void*);
} // namespace wm
