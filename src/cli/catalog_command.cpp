#include "weapon_meld/cli/console.h"
#include "weapon_meld/game/native1523.h"
#include "weapon_meld/rng/planner.h"
#include <algorithm>

namespace wm {
namespace {
constexpr size_t WeaponsPerPage = 4;

struct CatalogWeapon {
    UInt32 id, mask;
};

struct Catalog {
    UInt32 loadedRecipes = 0;
    std::array<UInt32, WeaponTypeCount> typeScopes{};
    std::vector<CatalogWeapon> ids;
};

bool hasPositiveWeight(const WeaponPool& pool, const WeightedWeapon& row) {
    for (UInt32 grade = 0; grade < pool.gradeCount; ++grade) {
        if (pool.gradeWeights[grade] && row.gradeWeights[grade]) {
            return true;
        }
    }
    return false;
}

Catalog queryCatalog(Address base, const cli::Command& command) {
    Catalog catalog;
    for (UInt32 branch = 0; branch < RecipeCount; ++branch) {
        const auto bit = 1u << branch;
        if (!(command.scope & bit)) {
            continue;
        }
        UInt32 key = 0;
        WeaponPool pool;
        SelectionPlan plan;
        if (!readRecipeKey(base, branch, key) || !readPool(base, branch, key, pool) ||
            !plan.build(pool)) {
            continue;
        }
        catalog.loadedRecipes |= bit;
        for (const auto& row : pool.rows) {
            if (!hasPositiveWeight(pool, row)) {
                continue;
            }
            catalog.typeScopes[row.weapon.type] |= bit;
            if (row.weapon.type == command.target.type) {
                catalog.ids.push_back({row.weapon.id, bit});
            }
        }
    }
    return catalog;
}

std::vector<CatalogWeapon> mergeByWeaponId(std::vector<CatalogWeapon>& ids) {

    std::sort(ids.begin(), ids.end(),
              [](CatalogWeapon item, CatalogWeapon other) { return item.id < other.id; });
    std::vector<CatalogWeapon> merged;
    for (auto item : ids) {
        if (!merged.empty() && merged.back().id == item.id) {
            merged.back().mask |= item.mask;
        } else {
            merged.push_back(item);
        }
    }

    return merged;
}
} // namespace

void Console::showTypeSummary(UInt32 scope, const std::array<UInt32, WeaponTypeCount>& typeScopes) {
    if (scope == BothKulveScopes) {
        message("kt1: 金色炼金术 | kt2: 皇金炼金术", "kt1: Kulve Alchemy | kt2: Kjárr Alchemy");
    } else if (scope == SafiScope) {
        message("safi: 冥赤龙之炼金术", "safi: Safi Alchemy");
    } else if (scope == KulveCommonScope) {
        message("kt1: 金色炼金术", "kt1: Kulve Alchemy");
    } else {
        message("kt2: 皇金炼金术", "kt2: Kjárr Alchemy");
    }
    // Group identical eligibility once. Each line fits the console even for localized names.
    for (UInt32 group : {SafiScope, BothKulveScopes, KulveCommonScope, KjarrScope}) {
        unsigned entriesOnLine = 0;
        char text[384]{};
        size_t usedBytes = 0;
        for (UInt32 type = 0; type < WeaponTypeCount; ++type) {
            if (typeScopes[type] != group) {
                continue;
            }

            if (!entriesOnLine) {
                usedBytes = size_t(std::snprintf(text, sizeof(text), "[%s] ", cli::branches(group)));
            }
            int written =
                std::snprintf(text + usedBytes, sizeof(text) - usedBytes, "%s%s %s",
                              entriesOnLine ? "  |  " : "", cli::tokens[type], typeName(type));
            if (written < 0 || size_t(written) >= sizeof(text) - usedBytes) {
                break;
            }
            usedBytes += size_t(written);
            if (++entriesOnLine == 4) {
                line(text);
                entriesOnLine = 0;
                text[0] = 0;
            }
        }
        if (entriesOnLine) {
            line(text);
        }
    }
    const char* recipeToken = cli::commandScope(scope);
    print("查武器名称和 ID：$rng wmeld %s list gs", "For weapon names and IDs: $rng wmeld %s list gs",
          recipeToken);
}

void Console::list(const cli::Command& command) {
    auto catalog = queryCatalog(runtime_.host->exeBase, command);
    if (!catalog.loadedRecipes) {
        message("未读到配方资源。请进入炼金界面后重试。",
                "Recipe data unavailable. Open the Elder Melder and retry.");
        return;
    }
    if (catalog.loadedRecipes != command.scope) {
        print("只读到了 %s，其他配方未就绪。", "Only %s loaded; other recipes are unavailable.",
              cli::branches(catalog.loadedRecipes));
    }

    if (command.target.type == AnyWeaponField) {
        showTypeSummary(command.scope, catalog.typeScopes);
        return;
    }
    const auto merged = mergeByWeaponId(catalog.ids);
    UInt32 pages = UInt32((merged.size() + WeaponsPerPage - 1) / WeaponsPerPage);
    if (!pages) {
        message("所选配方没有此类型。", "This type is absent from the selected recipes.");
        return;
    }
    if (command.page > pages) {
        print("页码超出范围：1–%u。", "Page out of range: 1-%u.", pages);
        return;
    }
    print("%s / %s  ·  ID + 武器名  (%u/%u)", "%s / %s  |  ID + weapon  (%u/%u)",
          cli::commandScope(command.scope), typeName(command.target.type), command.page, pages);
    for (size_t position = (command.page - 1) * WeaponsPerPage;
         position < merged.size() && position < command.page * WeaponsPerPage; ++position) {
        auto item = merged[position];
        char name[192]{};
        UInt32 branch = firstBranch(item.mask);
        weaponLabel(branch, {command.target.type, item.id}, name, sizeof(name));
        if (command.scope == BothKulveScopes) {
            print("%s  [%s]", "%s  [%s]", name, cli::branches(item.mask));
        } else {
            line(name);
        }
    }
}

} // namespace wm
