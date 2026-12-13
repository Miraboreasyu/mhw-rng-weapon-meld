#pragma once
#include "weapon_meld/rng/weapon_pool.h"

namespace wm::cli {
inline constexpr const char* tokens[] = {"gs", "sns", "db", "ls", "hammer", "hh",  "lance",
                                         "gl", "sa",  "cb", "ig", "bow",    "lbg", "hbg"};
inline constexpr const char* zhTypes[] = {"大剑", "片手剑", "双剑", "太刀",   "大锤", "狩猎笛", "长枪",
                                          "铳枪", "斩斧",   "盾斧", "操虫棍", "弓",   "轻弩",   "重弩"};
inline constexpr const char* enTypes[] = {
    "Great Sword",  "Sword & Shield", "Dual Blades", "Long Sword",   "Hammer",        "Hunting Horn",
    "Lance",        "Gunlance",       "Switch Axe",  "Charge Blade", "Insect Glaive", "Bow",
    "Light Bowgun", "Heavy Bowgun"};
enum class Operation { Help, List, Next, Watch, Off, Status, Bad };
enum class Error { Usage, Scope, Weapon, Id, Count, Page };

struct Command {
    Operation op = Operation::Bad;
    Error error = Error::Usage;
    UInt32 scope = 0;
    Weapon target{};
    UInt32 count = 1, page = 1;
};

bool equals(const char* left, const char* right) noexcept;
UInt32 recipeScope(const char* token) noexcept;
const char* branches(UInt32 mask) noexcept;

inline const char* commandScope(UInt32 mask) noexcept {
    return mask == BothKulveScopes ? "kt" : branches(mask);
}

Command parse(int count, const char* const* tokens) noexcept;
} // namespace wm::cli
