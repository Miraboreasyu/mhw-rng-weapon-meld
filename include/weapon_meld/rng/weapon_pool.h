#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace wm {
using UInt32 = std::uint32_t;
constexpr UInt32 AnyWeaponField = 0xffffffffu;
constexpr UInt32 MaxGrades = 15;
constexpr UInt32 MaxWeaponRows = 2048;
constexpr UInt32 WeaponTypeCount = 14;
constexpr UInt32 RecipeCount = 3;
constexpr UInt32 MaxWeaponId = 65535;
constexpr UInt32 SafiScope = 1, KulveCommonScope = 2, KjarrScope = 4;
constexpr UInt32 BothKulveScopes = KulveCommonScope | KjarrScope;

inline UInt32 firstBranch(UInt32 mask) noexcept {
    if (mask & SafiScope) {
        return 0;
    }
    if (mask & KulveCommonScope) {
        return 1;
    }
    return 2;
}

struct Weapon {
    UInt32 type = AnyWeaponField, id = AnyWeaponField;
};

struct WeightedWeapon {
    Weapon weapon;
    std::array<UInt32, MaxGrades> gradeWeights{};
};

struct WeaponPool {
    unsigned gradeCount = 0;
    std::array<UInt32, MaxGrades> gradeWeights{};
    std::vector<WeightedWeapon> rows;
};

} // namespace wm
