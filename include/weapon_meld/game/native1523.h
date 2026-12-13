#pragma once
#include "weapon_meld/game/native_memory.h"
#include "mhw_rng_api.h"

namespace wm {
constexpr UInt32 MeldDrawReturnRva = 0x01105c5b, RecipeTableRva = 0x03edec5c;
constexpr CodeFingerprint controlFingerprints[] = {
    {0x1111900, 0x65, 0x7f51b154},  {0x1111b40, 0x1c, 0xfd88c469},  {0x1105ba0, 0x196, 0xc95d822b},
    {0x18bcfd2, 0x3c0, 0xefe75a2d}, {0x18bd3f2, 0x216, 0x66557029}, {0x18b9300, 0x10d, 0x3b12629a},
    {0x2174d06, 0x42, 0xa7251440},  {0x2174e40, 0x1f, 0xd715d5d0},  {0x462700, 0x1d, 0x19074eba},
    {0x1355140, 0x2e, 0x5ddcdb5b},  {0x135dad0, 0xa4, 0x0c02e682}};

struct PoolLayout {
    UInt32 grades, gradeTable, weaponTable, gradeTableVtable, weaponTableVtable, gradeRowVtable,
        weaponRowVtable, key, gradeWeightsOffset, type, id, weaponWeightsOffset;
};

constexpr PoolLayout SafiLayout{15,        0x5012ab0, 0x5012ab8, 0x2f83d58, 0x2f83f88, 0x2f16310,
                                0x2f16548, 0x48,      0x0c,      0x48,      0x4c,      0x0c};
constexpr PoolLayout KulveLayout{5,         0x5012aa0, 0x5012aa8, 0x31dc3c8, 0x31dc480, 0x2f16838,
                                 0x2f168e8, 0x0c,      0x10,      0x0c,      0x10,      0x14};

struct MeldSlot {
    UInt32 branch = AnyWeaponField, key = 0, slot = AnyWeaponField;
};

bool matchesGameBuild(Address base, Address end) noexcept;
bool readRecipeKey(Address base, UInt32 branch, UInt32& key) noexcept;
bool readPool(Address base, UInt32 branch, UInt32 key, WeaponPool& pool);
bool readSlot(const MhwRngDrawContext* draw, Address base, MeldSlot& slot) noexcept;
} // namespace wm
