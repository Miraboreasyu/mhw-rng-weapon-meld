#pragma once
#include "weapon_meld/game/native_memory.h"

namespace wm {
constexpr CodeFingerprint nameFingerprints[] = {
    {0x197e4c0, 0xaf, 0x5ad838e8}, {0x1374820, 0x16c, 0xc785629f}, {0x1374a90, 0x51, 0x1284730b},
    {0x13747b0, 0x2e, 0x76556023}, {0x1b783b0, 0x0f, 0xa0d876f6},  {0x2244930, 0x2d, 0x6d5922e8}};
// type order from native 0x141374960 jump table / 0x141374A90 switch, NOT GUI list order.
constexpr UInt32 weaponTableOffsets[14] = {0x8,    0x1418, 0x2828, 0x3c50, 0x5060,  0x6470, 0x7880,
                                           0x8c90, 0xa0a0, 0xb4b0, 0xc8c0, 0x104f0, 0xdcd0, 0xf0e0};

struct NameKey {
    UInt32 branch;
    Weapon weapon;
}; // Recipe membership checked before rendering; game's name is per (type, local ID).

struct Label {
    char text[161]{};
};

bool matchesNameLayout(Address base, Address end) noexcept;
bool readWeaponName(Address base, NameKey key, Label& label) noexcept;
} // namespace wm
