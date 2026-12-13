#include "weapon_meld/cli/console.h"
#include "weapon_meld/game/weapon_names.h"

namespace wm {
using rule::OutcomeKind;

const char* Console::typeName(UInt32 type) const noexcept {
    return type < WeaponTypeCount ? translate(cli::zhTypes[type], cli::enTypes[type]) : "?";
}

void Console::targetLabel(UInt32 scope, Weapon weapon, char* destination,
                          size_t capacity) const noexcept {
    if (weapon.id == AnyWeaponField) {
        std::snprintf(destination, capacity, "%s", translate("只锁类型", "type only"));
    } else {
        weaponLabel(firstBranch(scope), weapon, destination, capacity);
    }
}

void Console::weaponLabel(UInt32 branch, Weapon weapon, char* destination,
                          size_t capacity) const noexcept {
    Label localized{};
    if (runtime_.hasNameLayout && runtime_.host &&
        readWeaponName(runtime_.host->exeBase, {branch, weapon}, localized)) {
        std::snprintf(destination, capacity, "%u  %s", weapon.id, localized.text);
    } else {
        std::snprintf(destination, capacity, "%u", weapon.id);
    }
}

const char* Console::outcomeText(OutcomeKind kind) const {
    switch (kind) {
    case OutcomeKind::Natural:
        return translate("原版自然命中", "natural match");
    case OutcomeKind::Planned:
        return translate("按目标生成", "targeted result");
    case OutcomeKind::Observed:
        return translate("观察到原抽", "observed original draw");
    case OutcomeKind::Missing:
        return translate("目标不在当前武器池；未扣次数", "not in current pool; no count used");
    case OutcomeKind::Limit:
        return translate("未找到匹配抽数；未扣次数", "search exhausted; no count used");
    case OutcomeKind::Unknown:
        return translate("资源未就绪；未扣次数", "resource unavailable; no count used");
    case OutcomeKind::Conflict:
        return translate("已有其他覆盖；未扣次数", "another modifier won; no count used");
    default:
        return translate("无", "none");
    }
}

void Console::showHelp(UInt32 mask) {
    const char* recipe = mask ? cli::commandScope(mask) : "safi";
    message("武器炼金  |  MIRA 控制台可按 Tab 补全；在游戏聊天框输入时，命令前加 $rng。",
            "Weapon Meld  |  Tab completes commands in MIRA. In game chat, prefix commands with $rng.");
    message("先选配方：safi 冥赤龙之炼金术  |  kt 两种绚辉龙配方",
            "Recipe first: safi = Safi Alchemy  |  kt = both Kulve recipes");
    message("kt1 金色炼金术  |  kt2 皇金炼金术", "kt1 = Kulve Alchemy  |  kt2 = Kjárr Alchemy");

    print("wmeld %s list  |  查看武器类型和缩写", "wmeld %s list  |  Show weapon types and shortcuts",
          recipe);
    print("wmeld %s list gs 2  |  查看大剑名称和 ID，第 2 页（不填页码看第 1 页）",
          "wmeld %s list gs 2  |  Great Sword names and IDs, page 2 (omit 2 for page 1)", recipe);
    message("selective  |  将 MIRA 切到 Selective 模式，再选下面一种锁定方式",
            "selective  |  Switch MIRA to Selective, then choose one of the two commands below");
    print("wmeld %s next gs --count 3  |  接下来 3 把只锁大剑，不限 ID",
          "wmeld %s next gs --count 3  |  Make the next 3 weapons Great Swords, any ID", recipe);
    if (!mask || mask == SafiScope) {
        message("wmeld safi next gs 251 --count 3  |  接下来 3 把都是赤龙断绝剑·爆破",
                "wmeld safi next gs 251 --count 3  |  3 copies of the Blast Great Sword (ID 251)");
    } else {
        print("wmeld %s next gs <ID> --count 3  |  把 <ID> 换成大剑清单中的数字，锁定 3 把",
              "wmeld %s next gs <ID> --count 3  |  Replace <ID> with a listed Great Sword ID",
              recipe);
    }
    message("--count 默认 1 把，按生成的武器计数，可跨批次。原版自然命中也算。",
            "--count: weapons, not batches (default 1). Can span batches. Natural matches count.");

    print("wmeld %s watch  |  取消锁定，只记录下一把原版结果（Observe 或 Selective）",
          "wmeld %s watch  |  Cancel target; record one normal roll (Observe or Selective)", recipe);
    message("wmeld status  |  查看剩余把数和最近结果",
            "wmeld status  |  Check the remaining count and latest result");
    message("wmeld off  |  取消锁定或观察", "wmeld off  |  Cancel targeting or observation");
}

void Console::showStatus() {
    auto state = runtime_.rules.snapshot();
    const auto& rule = state.rule;
    const auto& entry = state.last;
    if (rule.version) {
        char target[192]{};
        targetLabel(rule.mask, rule.target, target, sizeof(target));
        if (rule.remaining) {
            print("目标：%s / %s / %s；剩余 %u/%u 把。", "Target: %s / %s / %s | remaining %u/%u.",
                  cli::branches(rule.mask), typeName(rule.target.type), target, rule.remaining,
                  rule.total);
        } else {
            print("已完成：%s / %s / %s；剩余 0/%u 把。", "Completed: %s / %s / %s | remaining 0/%u.",
                  cli::branches(rule.mask), typeName(rule.target.type), target, rule.total);
        }
    } else {
        message("当前没有锁定目标。", "No target is armed.");
    }
    if (state.watch) {
        print("等待观察：%s。", "Watching the next %s result.", cli::branches(state.watchMask));
    }
    if (entry.kind != OutcomeKind::None) {
        char item[192]{};
        if (entry.weapon.type < WeaponTypeCount) {
            weaponLabel(entry.branch, entry.weapon, item, sizeof(item));
        }
        print("最近：%s | %s #%u | %s %s", "Latest: %s | %s #%u | %s %s", outcomeText(entry.kind),
              cli::branches(1u << entry.branch), entry.slot + 1,
              entry.weapon.type < WeaponTypeCount ? cli::tokens[entry.weapon.type] : "", item);
    }
    if (!rule.remaining && !state.watch && entry.kind == OutcomeKind::None) {
        message("从 $rng wmeld safi list 或 $rng wmeld kt list 开始。",
                "Start with $rng wmeld safi list or $rng wmeld kt list.");
    }
}

void Console::showError(cli::Error error) {
    switch (error) {
    case cli::Error::Scope:
        message("先写配方：safi、kt、kt1 或 kt2，例如 $rng wmeld safi list。",
                "Put the recipe first: safi, kt, kt1 or kt2. Example: $rng wmeld safi list.");
        break;
    case cli::Error::Weapon:
        message("需要有效类型，例如 gs。用 <配方> list 查看可用类型。",
                "Choose a valid weapon type, e.g. gs. Use <recipe> list for types.");
        break;
    case cli::Error::Id:
        message("ID 应是清单里的十进制数字；不填 ID 就只锁类型。",
                "Use a decimal ID from list, or omit it to lock only the type.");
        break;
    case cli::Error::Count:
        message("--count 后只填一次正整数，例如 --count 3。",
                "Supply --count once with a positive integer, e.g. --count 3.");
        break;
    case cli::Error::Page:
        message("页码从 1 开始，例如 safi list gs 2。", "Pages start at 1, e.g. safi list gs 2.");
        break;
    default:
        message("无效命令。输入 $rng wmeld help 查看示例。",
                "Invalid command. Type $rng wmeld help for examples.");
        break;
    }
}

} // namespace wm
