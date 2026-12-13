#include "weapon_meld/plugin/runtime.h"
#include "weapon_meld/game/native1523.h"
#include "weapon_meld/rng/planner.h"

namespace wm {
using rule::OutcomeKind;

namespace {
// A post callback is consumable only by the original thread, stack, slot, and rule revision.
struct PendingDraw {
    rule::Revision revision = 0;
    Address instance = 0, stack = 0;
    UInt32 branch = 0, slot = 0;

    bool matches(const MhwRngDrawContext& draw, const MeldSlot& current) const noexcept {
        return instance == draw.rngInstance && stack == draw.callerRegs->callerRsp &&
               branch == current.branch && slot == current.slot;
    }
};

thread_local PendingDraw pending;
constexpr UInt32 RequiredPostFlags =
    kMhwRngDrawFlagCanModify | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw;
constexpr UInt32 NearbyProbeCount = 96;

bool chooseReplacement(const SelectionPlan& plan, const rule::TargetRule& rule, UInt32 branch,
                       UInt32 vanilla, UInt32& replacement, Weapon& outcome) {
    if (plan.search(vanilla, rule.target, replacement, outcome, NearbyProbeCount)) {
        return true;
    }
    replacement = rule.fallbackDraws[branch];
    outcome = plan.weaponForDraw(replacement);
    return SelectionPlan::matches(outcome, rule.target) ||
           plan.search(vanilla, rule.target, replacement, outcome);
}

void handleTarget(Runtime& runtime, const MhwRngDrawContext& draw, const PendingDraw& ticket,
                  const MeldSlot& slot, const rule::TargetRule& target, MhwRngHookDecision& decision) {
    auto fail = [&](OutcomeKind why) {
        runtime.rules.recordFailure(ticket.revision, {why, slot.branch, slot.slot, {}});
    };
    if (draw.finalValue0 != draw.vanillaValue0 || (draw.callFlags & kMhwRngDrawFlagOverridden)) {
        fail(OutcomeKind::Conflict);
        return;
    }
    try {
        WeaponPool pool;
        SelectionPlan plan;
        if (!readPool(runtime.host->exeBase, slot.branch, slot.key, pool) || !plan.build(pool)) {
            fail(OutcomeKind::Unknown);
            return;
        }
        if (!plan.eligible(target.target)) {
            fail(OutcomeKind::Missing);
            return;
        }
        UInt32 replacement = 0;
        Weapon outcome;
        if (!chooseReplacement(plan, target, slot.branch, draw.vanillaValue0, replacement, outcome)) {
            fail(OutcomeKind::Limit);
            return;
        }
        const auto kind =
            replacement == draw.vanillaValue0 ? OutcomeKind::Natural : OutcomeKind::Planned;
        runtime.rules.consume(ticket.revision, {kind, slot.branch, slot.slot, outcome}, decision,
                              draw.vanillaValue0, replacement);
    } catch (...) {
        fail(OutcomeKind::Unknown);
    }
}
} // namespace

void __fastcall beforeDraw(const MhwRngDrawContext* draw, MhwRngHookDecision* decision,
                           void* userData) {
    if (!decision) {
        return;
    }
    decision->action = kMhwRngActionContinue;
    pending = {};
    auto& runtime = *static_cast<Runtime*>(userData);
    const auto revision = runtime.rules.activeRevision();
    MeldSlot slot;
    if (!revision || !draw || !runtime.host || draw->activeCondId ||
        runtime.engineMode() != kMhwRngModeSelective || !readSlot(draw, runtime.host->exeBase, slot) ||
        !runtime.rules.acceptsBranch(revision, slot.branch)) {
        return;
    }
    pending = {revision, draw->rngInstance, draw->callerRegs->callerRsp, slot.branch, slot.slot};
    decision->action = kMhwRngActionFilterVanilla;
}

void __fastcall afterDraw(const MhwRngDrawContext* draw, MhwRngHookDecision* decision, void* userData) {
    if (!decision) {
        return;
    }
    decision->action = kMhwRngActionContinue;
    if (!draw || (draw->callFlags & RequiredPostFlags) != RequiredPostFlags) {
        return;
    }
    const PendingDraw ticket = pending;
    pending = {};
    auto& runtime = *static_cast<Runtime*>(userData);
    MeldSlot slot;
    rule::TargetRule target;
    if (!ticket.revision || !runtime.host || draw->activeCondId ||
        runtime.engineMode() != kMhwRngModeSelective || !readSlot(draw, runtime.host->exeBase, slot) ||
        !ticket.matches(*draw, slot) || !runtime.rules.getActiveRule(ticket.revision, target)) {
        return;
    }
    handleTarget(runtime, *draw, ticket, slot, target, *decision);
}

void __fastcall observeDraw(const MhwRngDrawContext* draw, void* userData) {
    auto& runtime = *static_cast<Runtime*>(userData);
    const auto revision = runtime.rules.watchRevision();
    MeldSlot slot;
    if (!revision || !runtime.host || !draw || !(draw->callFlags & kMhwRngDrawFlagHasVanilla) ||
        (draw->callFlags & kMhwRngDrawFlagOverridden) || !readSlot(draw, runtime.host->exeBase, slot) ||
        !runtime.rules.acceptsWatchBranch(revision, slot.branch)) {
        return;
    }
    try {
        WeaponPool pool;
        SelectionPlan plan;
        if (readPool(runtime.host->exeBase, slot.branch, slot.key, pool) && plan.build(pool)) {
            auto weapon = plan.weaponForDraw(draw->vanillaValue0);
            if (weapon.type < WeaponTypeCount) {
                runtime.rules.recordObservation(
                    revision, {OutcomeKind::Observed, slot.branch, slot.slot, weapon});
                return;
            }
        }
    } catch (...) {
    }
    runtime.rules.recordObservation(revision, {OutcomeKind::Unknown, slot.branch, slot.slot, {}});
}

void __fastcall onLifecycle(const MhwRngEventInfo* event, void* userData) {
    if (!event) {
        return;
    }
    auto& rules = static_cast<Runtime*>(userData)->rules;
    switch (event->eventKind) {
    case kMhwRngEventEngineMode:
        rules.changeMode(event->engineMode);
        break;
    case kMhwRngEventEpochReset:
    case kMhwRngEventMasterSeed:
    case kMhwRngEventClearAllRules:
    case kMhwRngEventStateRestored:
        rules.reset();
        break;
    default:
        break; // Language changes do not affect targeting.
    }
}
} // namespace wm
