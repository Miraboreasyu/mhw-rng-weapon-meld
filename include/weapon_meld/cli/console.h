#pragma once
#include "weapon_meld/plugin/runtime.h"
#include "weapon_meld/cli/cli.h"
#include <cstdio>

namespace wm {
// Short-lived per invocation. No borrowed game string or rule lock escapes the command.
class Console {
    Runtime& runtime_;

    const char* translate(const char* chinese, const char* english) const noexcept {
        return MhwRng_Tr(runtime_.host, chinese, english);
    }

    void line(const char* text) const {
        if (runtime_.host && runtime_.host->ChatPrint) {
            runtime_.host->ChatPrint(text);
        }
    }

    void message(const char* chinese, const char* english) const {
        line(translate(chinese, english));
    }

    template <class... Args> void print(const char* chinese, const char* english, Args... args) const {
        char text[512]{};
        std::snprintf(text, sizeof(text), translate(chinese, english), args...);
        line(text);
    }

    const char* typeName(UInt32 type) const noexcept;
    const char* outcomeText(rule::OutcomeKind kind) const;
    void weaponLabel(UInt32 branch, Weapon weapon, char* destination, size_t capacity) const noexcept;
    void targetLabel(UInt32 branchMask, Weapon weapon, char* destination,
                     size_t capacity) const noexcept;
    void showStatus();
    void showHelp(UInt32 scope);
    void showError(cli::Error error);
    void list(const cli::Command& command);
    void showTypeSummary(UInt32 scope, const std::array<UInt32, WeaponTypeCount>& available);
    void arm(const cli::Command& command);
    void watch(UInt32 scope);

public:
    explicit Console(Runtime& runtime) : runtime_(runtime) {}

    void dispatch(const cli::Command& command);
};
} // namespace wm
