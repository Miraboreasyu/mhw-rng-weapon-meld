#pragma once
#include "weapon_meld/game/weapon_names.h"
#include "weapon_meld/game/native1523.h"
#include "weapon_meld/rng/planner.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>
#include "weapon_meld/rng/rule_state.h"

#include "test_support.h"

namespace wm::test {
using Mem = std::vector<unsigned char>;

template <class T> void put(Address a, T v) {
    std::memcpy(reinterpret_cast<void*>(a), &v, sizeof(v));
}

inline Address at(Mem& a) {
    return reinterpret_cast<Address>(a.data());
}

struct Resource {
    Mem object, rowPointers;
    std::vector<Mem> rows;

    Resource(size_t n) : object(0xd0), rowPointers(8 * n), rows(n, Mem(0x60)) {}

    void setup(Address base, UInt32 tableVtable, UInt32 rowVtable) {
        put(at(object), base + tableVtable);
        put(at(object) + 0xb8, UInt32(rows.size()));
        put(at(object) + 0xc8, at(rowPointers));
        for (size_t i = 0; i < rows.size(); ++i) {
            put(at(rowPointers) + 8 * i, at(rows[i]));
            put(at(rows[i]), base + rowVtable);
        }
    }
};

struct Tables {
    Resource grade{3}, weapon{5};

    void setup(Address base, PoolLayout s, WeaponPool p) {
        grade.setup(base, s.gradeTableVtable, s.gradeRowVtable);
        weapon.setup(base, s.weaponTableVtable, s.weaponRowVtable);
        put(base + s.gradeTable, at(grade.object));
        put(base + s.weaponTable, at(weapon.object));
        for (UInt32 j = 0; j < 3; ++j) {
            Address a = at(grade.rows[j]);
            put(a + s.key, 1000 + j);
            for (UInt32 g = 0; g < s.grades; ++g) {
                put(a + s.gradeWeightsOffset + 4 * g, p.gradeWeights[g]);
            }
        }
        for (UInt32 j = 0; j < weapon.rows.size(); ++j) {
            Address a = at(weapon.rows[j]);
            put(a + s.type, p.rows[j].weapon.type);
            put(a + s.id, p.rows[j].weapon.id);
            for (UInt32 g = 0; g < s.grades; ++g) {
                put(a + s.weaponWeightsOffset + 4 * g, p.rows[j].gradeWeights[g]);
            }
        }
    }
};

struct DllScenarios {
    using Init = bool (*)(const MhwRngHostApi*, MhwRngPluginId);
    using Shutdown = void (*)();
    using Info = const MhwRngPluginDescriptor* (*)();
    Address base = 0, end = 0;
    HMODULE dll = nullptr;
    Init init = nullptr;
    Shutdown stop = nullptr;
    MhwRngHostApi hostApi{};
    Tables safiTables, kulveTables;
    Mem resident = Mem(0x11800);
    std::vector<Mem> books{14, Mem(0x110)}, words{14, Mem(512 * 8)}, data{14, Mem(0x70)};
    std::string labels[14];
    Mem ui = Mem(0xa690), oldSession = Mem(0x54a00), channelA = Mem(64), channelB = Mem(64),
        sessionA = Mem(0xc000), sessionB = Mem(0xc000), stack = Mem(256);
    MhwRngCallerRegs registers{};
    MhwRngDrawContext draw{};
    MhwRngHookDecision decision{};
    MhwRngEventInfo event{};
    WeaponPool safiPool = samplePool(15);
    UInt32 naturalDraw = 0, nonmatchingDraw = 0;

    // The SDK's function pointers for mode, language and chat have no context parameter.
    // Keep this single-host test state here; the production plugin uses registration userData.
    inline static void *observerData = nullptr, *lifecycleData = nullptr, *commandData = nullptr,
                       *completerData = nullptr;
    inline static MhwRngObserverFn observe = nullptr;
    inline static bool observerRemoved = false;
    inline static std::string message;
    inline static std::vector<std::string> logLines;
    inline static MhwRngHookDesc hooks{};
    inline static MhwRngSubcommandFn commandHandler = nullptr;
    inline static const char* uiLang = "zh";
    inline static MhwRngSubcommandCompleteFn completion = nullptr;

    inline static MhwRngLifecycleFn lifecycle = nullptr;
    inline static UInt32 engineMode = 3;
    inline static bool slotHookRemoved = false, lifecycleRemoved = false;

    static bool has(const char* text);
    static void run(std::initializer_list<const char*> args);
    void initializeHost();
    void testLabelsAndPages();
    void initializeDraw();
    UInt32 pre();
    UInt32 post(UInt32 seed);
    void branch(UInt32 b);
    void arm();
    UInt32 effectiveDraw(UInt32 raw);
    void expectRemaining(const char* fraction);
    void slot(UInt32 i, UInt32 n);
    void testScopeAndTargets();
    void testCountsAndLanguages();
    void testConcurrentSlotsAndCompletion();
    void testKulveAndWatch();
    void testBilingualCommandSurface();
    void testTeardownAndNumericFallback();
};
} // namespace wm::test
