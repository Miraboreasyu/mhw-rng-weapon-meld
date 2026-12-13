#pragma once
#include "weapon_meld/rng/weapon_pool.h"
#include "mhw_rng_api.h"
#include <windows.h>
#include <atomic>

namespace wm::rule {
using Revision = std::uint64_t;
enum class OutcomeKind : UInt32 { None, Natural, Planned, Missing, Limit, Unknown, Conflict, Observed };

struct Outcome {
    OutcomeKind kind = OutcomeKind::None;
    UInt32 branch = 0, slot = 0;
    Weapon weapon{};
};

struct TargetRule {
    Revision version = 0;
    UInt32 mask = 0, remaining = 0, total = 0;
    Weapon target{};
    UInt32 fallbackDraws[3]{};
};

struct RuleState {
    Revision epoch = 0;
    TargetRule rule{};
    Revision watch = 0;
    UInt32 watchMask = 0;
    Outcome last{};
};

class RuleBook {
    SRWLOCK mutex_ = SRWLOCK_INIT;
    RuleState state_{};
    std::atomic<Revision> activeRevision_{0}, watchRevision_{0};

    struct SharedGuard {
        SRWLOCK* mutex;

        explicit SharedGuard(SRWLOCK& lock) : mutex(&lock) {
            AcquireSRWLockShared(mutex);
        }

        ~SharedGuard() {
            ReleaseSRWLockShared(mutex);
        }
    };

    struct ExclusiveGuard {
        SRWLOCK* mutex;

        explicit ExclusiveGuard(SRWLOCK& lock) : mutex(&lock) {
            AcquireSRWLockExclusive(mutex);
        }

        ~ExclusiveGuard() {
            ReleaseSRWLockExclusive(mutex);
        }
    };

    void advanceEpoch() noexcept {
        if (++state_.epoch == 0) {
            ++state_.epoch;
        }
    }

public:
    RuleState snapshot() noexcept {
        SharedGuard guard(mutex_);
        return state_;
    }

    Revision activeRevision() const noexcept {
        return activeRevision_.load(std::memory_order_acquire);
    }

    Revision watchRevision() const noexcept {
        return watchRevision_.load(std::memory_order_acquire);
    }

    Revision reset(bool history = false) noexcept {
        ExclusiveGuard guard(mutex_);
        advanceEpoch();
        state_.rule = {};
        state_.watch = 0;
        state_.watchMask = 0;
        if (history) {
            state_.last = {};
        }
        activeRevision_.store(0, std::memory_order_release);
        watchRevision_.store(0, std::memory_order_release);
        return state_.epoch;
    }

    bool arm(Revision version, TargetRule target) noexcept {
        ExclusiveGuard guard(mutex_);
        if (state_.epoch != version || !target.mask || !target.total) {
            return false;
        }
        advanceEpoch();
        target.version = state_.epoch;
        target.remaining = target.total;
        state_.rule = target;
        state_.watch = 0;
        state_.watchMask = 0;
        watchRevision_.store(0, std::memory_order_release);
        activeRevision_.store(state_.epoch, std::memory_order_release);
        return true;
    }

    bool watch(Revision version, UInt32 recipeMask) noexcept {
        ExclusiveGuard guard(mutex_);
        if (version != state_.epoch) {
            return false;
        }
        advanceEpoch();
        state_.rule = {};
        activeRevision_.store(0, std::memory_order_release);
        state_.watch = state_.epoch;
        state_.watchMask = recipeMask;
        watchRevision_.store(state_.epoch, std::memory_order_release);
        return true;
    }

    void changeMode(UInt32 mode) noexcept {
        ExclusiveGuard guard(mutex_);
        const bool dropRule = state_.rule.remaining && mode != kMhwRngModeSelective;
        const bool dropWatch =
            state_.watch && mode != kMhwRngModeObserveOnly && mode != kMhwRngModeSelective;
        advanceEpoch(); // invalidate in-progress CLI preflight regardless
        if (dropRule) {
            state_.rule = {};
            activeRevision_.store(0, std::memory_order_release);
        }
        if (dropWatch) {
            state_.watch = 0;
            state_.watchMask = 0;
            watchRevision_.store(0, std::memory_order_release);
        }
    }

    bool acceptsBranch(Revision version, UInt32 branch) noexcept {
        SharedGuard guard(mutex_);
        return version && state_.rule.version == version && state_.rule.remaining &&
               (state_.rule.mask & (1u << branch));
    }

    bool getActiveRule(Revision version, TargetRule& out) noexcept {
        SharedGuard guard(mutex_);
        if (!version || state_.rule.version != version || !state_.rule.remaining) {
            return false;
        }
        out = state_.rule;
        return true;
    }

    void recordFailure(Revision version, Outcome outcome) noexcept {
        ExclusiveGuard guard(mutex_);
        if (version && state_.rule.version == version && state_.rule.remaining) {
            state_.last = outcome;
        }
    }

    // Fix decision and consume exactly one slot at the same linearization point; no host/game call
    // while locked.
    bool consume(Revision version, Outcome outcome, MhwRngHookDecision& decision, UInt32 vanilla,
                 UInt32 final) noexcept {
        ExclusiveGuard guard(mutex_);
        if (!version || state_.rule.version != version || !state_.rule.remaining ||
            !(state_.rule.mask & (1u << outcome.branch))) {
            return false;
        }
        if (vanilla != final) {
            decision.action = kMhwRngActionReturnValue;
            decision.value0 = final;
        }
        state_.last = outcome;
        if (!--state_.rule.remaining) {
            activeRevision_.store(0, std::memory_order_release);
        }
        return true;
    }

    bool acceptsWatchBranch(Revision version, UInt32 branch) noexcept {
        SharedGuard guard(mutex_);
        return version && state_.watch == version && (state_.watchMask & (1u << branch));
    }

    void recordObservation(Revision version, Outcome outcome) noexcept {
        ExclusiveGuard guard(mutex_);
        if (!version || state_.watch != version || !(state_.watchMask & (1u << outcome.branch))) {
            return;
        }
        state_.last = outcome;
        state_.watch = 0;
        state_.watchMask = 0;
        watchRevision_.store(0, std::memory_order_release);
    }
};
} // namespace wm::rule
