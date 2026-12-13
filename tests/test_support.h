#pragma once
#include "weapon_meld/rng/planner.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace wm::test {
extern int checks;
extern std::ofstream transcript;
#define CHECK(x)                                                                                       \
    do {                                                                                               \
        ++checks;                                                                                      \
        if (!(x)) {                                                                                    \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x);                          \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (0)

Weapon scalarWeapon(const WeaponPool& pool, UInt32 seed);
WeaponPool samplePool(UInt32 grades);
void testSelection();
void runDllScenarios();
} // namespace wm::test
