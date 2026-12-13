#include "weapon_meld/cli/console.h"
#include "weapon_meld/game/native1523.h"
#include "weapon_meld/rng/planner.h"

namespace wm {
using rule::Revision;
using rule::TargetRule;

namespace {
constexpr UInt32 PreflightProbeStart = 0x24175bbdu;

struct Preflight {
    TargetRule rule;
    bool hasLoadedRecipe = false;
};

// Expensive table access and the bounded target search happen before acquiring the rule lock.
Preflight preflightTarget(Address base, const cli::Command& command) {
    Preflight result;
    auto& candidate = result.rule;
    candidate.target = command.target;
    candidate.total = command.count;

    for (UInt32 branch = 0; branch < RecipeCount; ++branch) {
        if (!(command.scope & (1u << branch))) {
            continue;
        }

        UInt32 key = 0;
        WeaponPool pool;
        SelectionPlan plan;
        if (!readRecipeKey(base, branch, key) || !readPool(base, branch, key, pool) ||
            !plan.build(pool)) {
            continue;
        }
        result.hasLoadedRecipe = true;
        Weapon hit;
        UInt32 fallback = 0;
        if (plan.search(PreflightProbeStart, command.target, fallback, hit)) {
            candidate.fallbackDraws[branch] = fallback;
            candidate.mask |= 1u << branch;
        }
    }
    return result;
}
} // namespace

void Console::arm(const cli::Command& command) {
    const Revision token = runtime_.rules.snapshot().epoch;
    if (runtime_.engineMode() != kMhwRngModeSelective) {
        message("未启用：next 需要 MIRA Selective 模式。原有设置不变。",
                "Not armed: next needs MIRA Selective mode. Existing settings unchanged.");
        return;
    }
    const auto checked = preflightTarget(runtime_.host->exeBase, command);
    const auto& candidate = checked.rule;
    if (!candidate.mask) {
        if (!checked.hasLoadedRecipe) {
            message("未启用：配方资源未就绪。原有设置不变。",
                    "Not armed: recipe data unavailable. Existing settings unchanged.");
        } else {
            message("未启用：在所选配方中未能验证这个目标。原有设置不变。",
                    "Not armed: no selected recipe verified this target. Existing settings unchanged.");
        }
        return;
    }
    if (runtime_.engineMode() != kMhwRngModeSelective || !runtime_.rules.arm(token, candidate)) {
        message("状态已改变；未替换较新的设置。", "State changed; newer settings were not replaced.");
        return;
    }
    char name[192]{};
    targetLabel(candidate.mask, command.target, name, sizeof(name));
    print("已锁定：%s / %s / %s；接下来 %u 把。", "Armed: %s / %s / %s | next %u generated weapon(s).",
          cli::branches(candidate.mask), typeName(command.target.type), name, command.count);
    if (candidate.mask != command.scope) {
        print("仅 %s 已验证；其他配方不介入、不扣次数。",
              "Only %s verified; other recipes are untouched and do not count.",
              cli::branches(candidate.mask));
    }
}

void Console::watch(UInt32 scope) {
    const auto revision = runtime_.rules.snapshot().epoch;
    const auto mode = runtime_.engineMode();
    if (mode != kMhwRngModeObserveOnly && mode != kMhwRngModeSelective) {
        message("watch 需要 ObserveOnly 或 Selective。", "watch needs ObserveOnly or Selective.");
        return;
    }
    if (runtime_.rules.watch(revision, scope)) {
        print("只读观察下一把：%s。", "Watching one original result: %s.", cli::branches(scope));
    } else {
        message("未更改较新的设置。", "Newer settings were preserved.");
    }
}

void Console::dispatch(const cli::Command& command) {
    try {
        switch (command.op) {
        case cli::Operation::Bad:
            showError(command.error);
            return;
        case cli::Operation::Help:
            showHelp(command.scope);
            return;
        case cli::Operation::Status:
            showStatus();
            return;
        case cli::Operation::Off:
            runtime_.rules.reset();
            message("已取消全部锁定和观察。", "Target and watch canceled.");
            return;
        case cli::Operation::List:
            list(command);
            return;
        case cli::Operation::Next:
            arm(command);
            return;
        case cli::Operation::Watch:
            watch(command.scope);
            return;
        }
    } catch (...) {
        message("读取配方出错；请重试。", "Unable to read recipe data. Please retry.");
    }
}

void __fastcall onCommand(int argc, const char* const* argv, const char*, void* userData) {
    auto& runtime = *static_cast<Runtime*>(userData);
    if (runtime.host) {
        Console(runtime).dispatch(cli::parse(argc, argv));
    }
}

void __fastcall completeCommand(const char*, int argc, const char* const* argv, const char*,
                                MhwRngCompletionSinkFn add, void* sink, void*) {
    if (!add) {
        return;
    }
    if (argc == 0) {
        for (auto token : {"safi", "kt", "kt1", "kt2", "status", "off", "help"}) {
            add(token, sink);
        }
        return;
    }
    if (!argv || !cli::recipeScope(argv[0])) {
        return;
    }
    if (argc == 1) {
        for (auto token : {"list", "next", "watch", "help"}) {
            add(token, sink);
        }
        return;
    }
    if (argc == 2 && (cli::equals(argv[1], "list") || cli::equals(argv[1], "next"))) {
        for (auto token : cli::tokens) {
            add(token, sink);
        }
        return;
    }
    if (argc >= 3 && cli::equals(argv[1], "next")) {
        for (int index = 3; index < argc; ++index) {
            if (cli::equals(argv[index], "--count") ||
                (argv[index] && !_strnicmp(argv[index], "--count=", 8))) {
                if (index == argc - 1 && cli::equals(argv[index], "--count")) {
                    for (auto number : {"1", "3", "10"}) {
                        add(number, sink);
                    }
                }
                return;
            }
        }
        if (argc <= 4) {
            add("--count", sink);
        }
    }
}

} // namespace wm
