#include "mock_host.h"
#include <atomic>
#include <thread>

namespace wm::test {
void DllScenarios::testLabelsAndPages() { // Presentation fixture: same local weapon number across all
                                          // fourteen
                                          // type-indexed tables.
    // Label strings in this harness are synthetic and never included in the plugin.
    put(base + 0x5011f00, at(resident));
    Label label{};
    for (UInt32 i = 0; i < 14; ++i) {
        labels[i] = std::string("验证·武器名称 ") + std::to_string(i);
        put(at(resident) + 0x58 + weaponTableOffsets[i] + 8ull * 104, at(data[i]));
        put(at(data[i]) + (i < 11 ? 0x44 : 0x4a), (unsigned short)350);
        put(at(data[i]) + 0x42, (unsigned short)77);
        put(base + 0x5012dc0 + (i + 0x30) * 8, at(books[i]));
        put(at(books[i]) + 0xd8, 512u);
        put(at(books[i]) + 0xf8, at(words[i]));
        put(at(words[i]) + 350 * 8, Address(labels[i].c_str()));
        CHECK(readWeaponName(base, {i % 3, {i, 104}}, label) && labels[i] == label.text);
    }
    put(at(resident) + 0x58 + 0x3c38 + 8 * 2, 77u);
    put(at(resident) + 0x58 + 0x3c3c + 8 * 2, 351);
    const char* alias = "验证·双刀特殊名称";
    put(at(words[2]) + 351 * 8, Address(alias));
    CHECK(readWeaponName(base, {0, {2, 104}}, label) && !std::strcmp(label.text, alias));
    put(at(resident) + 0x58 + 0x3c3c + 8 * 2, -1);
    CHECK(readWeaponName(base, {0, {2, 104}}, label) && labels[2] == label.text);
    CHECK(!readWeaponName(base, {3, {1, 104}}, label));
    CHECK(!readWeaponName(base, {0, {14, 104}}, label));
    CHECK(!readWeaponName(base, {0, {1, 321}}, label));
    for (auto name : {"safi", "kt1", "kt2"}) {
        run({name, "list", "sns"});
        CHECK(logLines.size() == 3 && logLines[1] == "101" && message == "104  " + labels[1]);
    }
    run({"kt2", "next", "sns", "104"});
    run({"status"});
    CHECK(std::any_of(logLines.begin(), logLines.end(),
                      [&](const std::string& l) { return l.find(labels[1]) != std::string::npos; }));
    run({"off"});
    const char* language2 = "火 · 火焰测试";
    put(at(words[1]) + 350 * 8, Address(language2));
    run({"safi", "list", "sns"});
    CHECK(message ==
          std::string("104  ") + language2); // live language change, no stale translation cache
    for (const char* bad :
         {"", "A\nnot a label", "\xed\xa0\x80", "\xf0\x80\x80\x80", "\xc1\x80", "\xc2\x81", "\x80"}) {
        put(at(words[1]) + 350 * 8, Address(bad));
        run({"safi", "list", "sns"});
        CHECK(message == "104");
    }
    std::string tooLong(161, 'x');
    put(at(words[1]) + 350 * 8, Address(tooLong.c_str()));
    run({"safi", "list", "sns"});
    CHECK(message == "104");
    put(at(words[1]) + 350 * 8, Address(1));
    run({"safi", "list", "sns"});
    CHECK(message == "104");
    put(at(words[1]) + 350 * 8, Address(labels[1].c_str()));
    put(at(books[1]) + 0xd8, 350u);
    run({"safi", "list", "sns"});
    CHECK(message == "104");
    put(at(books[1]) + 0xd8, 512u);
    put(base + 0x5012dc0 + (0x30 + 1) * 8, Address(0));
    run({"safi", "list", "sns"});
    CHECK(message == "104");
    put(base + 0x5012dc0 + (0x30 + 1) * 8, at(books[1]));
    for (UInt32 j = 0; j < 5; ++j) {
        put(at(safiTables.weapon.rows[j]) + SafiLayout.type, 0u);
    }
    run({"safi", "list", "gs", "1"});
    CHECK(logLines.size() == 5 && logLines.front().find("1/2") != std::string::npos &&
          logLines[1] == "100" && logLines[4] == "103");
    run({"safi", "list", "gs", "2"});
    CHECK(logLines.size() == 2 && message == "104  " + labels[0]);
    run({"safi", "list", "gs", "3"});
    CHECK(logLines.size() == 1 && message.find("页码") != std::string::npos);
    for (UInt32 j = 0; j < 5; ++j) {
        put(at(safiTables.weapon.rows[j]) + SafiLayout.type, UInt32(j % 3));
    }
}

void DllScenarios::testScopeAndTargets() {
    branch(0);
    CHECK(pre() == kMhwRngActionContinue);
    run({"safi", "list", "sns"});
    CHECK(message.find("104") != std::string::npos);
    for (UInt32 j = 0; j < 3; ++j) {
        branch(j);
        const char* f = j ? "kt" : "safi";
        run({f, "next", "sns", "104"});
        auto pool = samplePool(j ? 5 : 15);
        UInt32 seed = 0;
        while (scalarWeapon(pool, seed).id == 104) {
            ++seed;
        }
        CHECK(pre() == kMhwRngActionFilterVanilla);
        CHECK(post(seed) == kMhwRngActionReturnValue && scalarWeapon(pool, decision.value0).id == 104);
        CHECK(pre() == kMhwRngActionContinue);
        run({f, "next", "sns", "104"});
        while (scalarWeapon(pool, seed).id != 104) {
            ++seed;
        }
        CHECK(pre() == kMhwRngActionFilterVanilla && post(seed) == kMhwRngActionContinue);
    }
    branch(0);
    for (UInt32 n : {0u, 1u, 0x12345678u, 0xffffffffu}) {
        CHECK(effectiveDraw(n) == n);
    }
    arm();
    branch(1);
    for (UInt32 n : {0u, 1u, 0xf13dead1u}) {
        CHECK(effectiveDraw(n) == n);
    }
    branch(0);
    registers.r13 = 2;
    CHECK(pre() == kMhwRngActionContinue);
    branch(0);
    ++draw.origReturnRva;
    CHECK(pre() == kMhwRngActionContinue);
    --draw.origReturnRva;
    put(at(ui) + 0x28f4, 4u);
    CHECK(pre() == kMhwRngActionContinue);
    put(at(ui) + 0x28f4, 6u);
    draw.sourceKind = kMhwRngSrcMtNrandGlobal;
    CHECK(pre() == kMhwRngActionContinue);
    draw.sourceKind = kMhwRngSrcMtNrandPrivate;
    run({"off"});
    CHECK(pre() == kMhwRngActionContinue);
    arm();
    event.eventKind = kMhwRngEventClearAllRules;
    lifecycle(&event, lifecycleData);
    CHECK(pre() == kMhwRngActionContinue);
    arm();
    run({"safi", "next", "not-a-weapon"});
    CHECK(pre() == kMhwRngActionFilterVanilla);
    arm();
    run({"safi", "next", "sns", "bad-id"});
    CHECK(pre() == kMhwRngActionFilterVanilla);
    run({"off"});
    engineMode = 2;
    arm();
    engineMode = 3;
    CHECK(pre() == kMhwRngActionContinue);
    // The actual DLL must not care about the old host session data: local, lobby, or inaccessible.
    for (UInt32 sessionCase = 0; sessionCase < 3; ++sessionCase) {
        put(at(sessionA) + 0xbff0, (unsigned char)(sessionCase == 1));
        put(at(sessionB) + 0xbff0, (unsigned char)(sessionCase == 1));
        DWORD old = 0;
        if (sessionCase == 2) {
            CHECK(VirtualProtect((void*)(base + 0x51c4000), 0x1000, PAGE_NOACCESS, &old) !=
                  0); // fixture only, no game process
        }
        for (UInt32 b = 0; b < 3; ++b) {
            branch(b);
            const char* f = b == 0 ? "safi" : b == 1 ? "kt1" : "kt2";
            engineMode = 0;
            run({f, "list", "sns"});
            CHECK(message.find("104") != std::string::npos);
            engineMode = 1;
            run({f, "watch"});
            draw.callFlags =
                kMhwRngDrawFlagHasRegs | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw;
            draw.finalValue0 = draw.vanillaValue0 = 62;
            observe(&draw, observerData);
            run({"status"});
            CHECK(message.find(std::to_string(scalarWeapon(samplePool(b ? 5 : 15), 62).id)) !=
                  std::string::npos);
            engineMode = 3;
            run({f, "next", "sns", "104"});
            auto p = samplePool(b ? 5 : 15);
            UInt32 vanillaDraw = 17;
            while (scalarWeapon(p, vanillaDraw).id == 104) {
                ++vanillaDraw;
            }
            CHECK(scalarWeapon(p, effectiveDraw(vanillaDraw)).id == 104);
            CHECK(effectiveDraw(vanillaDraw) == vanillaDraw);
        }
        if (sessionCase == 2) {
            DWORD tmp = 0;
            CHECK(VirtualProtect((void*)(base + 0x51c4000), 0x1000, old, &tmp) != 0);
        }
    }
    branch(0);
    run({"safi", "next", "sns", "60000"});
    CHECK(message.find("未启用") != std::string::npos);
    for (UInt32 n : {0u, 1u, 0xa7b5c393u}) {
        CHECK(effectiveDraw(n) == n);
    }
    // A robust class-only selection must remain inside the live game's row pool, and never affect
    // the next slot.
    for (UInt32 b = 0; b < 3; ++b) {
        branch(b);
        auto p = samplePool(b ? 5 : 15);
        for (UInt32 n = 1; n < 64; ++n) {
            run({b == 0 ? "safi" : b == 1 ? "kt1" : "kt2", "next", "sns"});
            UInt32 v = effectiveDraw(n);
            CHECK(scalarWeapon(p, v).type == 1);
            CHECK(effectiveDraw(n + 709) == n + 709);
        }
    }
}

void DllScenarios::testCountsAndLanguages() {
    slot(0, 3);
    branch(0);
    while (scalarWeapon(safiPool, naturalDraw).id != 104) {
        ++naturalDraw;
    }
    while (scalarWeapon(safiPool, nonmatchingDraw).id == 104) {
        ++nonmatchingDraw;
    }
    run({"safi", "next", "sns", "104", "--count", "4"});
    expectRemaining("4/4");
    // Rejected inputs, bad scope/order and failed preflight must preserve the old rule.
    run({"next", "safi", "gs"});
    expectRemaining("4/4");
    run({"kulve", "next", "sns"});
    expectRemaining("4/4");
    run({"safi", "next", "sns", "--count", "0"});
    expectRemaining("4/4");
    run({"safi", "next", "sns", "--count"});
    expectRemaining("4/4");
    run({"safi", "next", "sns", "--count", "4294967296"});
    expectRemaining("4/4");
    run({"safi", "next", "sns", "--count", "2", "--count", "1"});
    expectRemaining("4/4");
    run({"safi", "next", "sns", "65000"});
    expectRemaining("4/4");
    run({"safi", "next", "xx"});
    expectRemaining("4/4");
    run({"safi", "list"});
    CHECK(has("sns") && has("片手剑") && has("冥赤龙之炼金术"));
    run({"kt", "list"});
    CHECK(has("kt1:") && has("kt2:"));
    run({"kt", "list", "sns"});
    CHECK(has("[kt1+kt2]"));
    branch(1);
    CHECK(effectiveDraw(nonmatchingDraw) == nonmatchingDraw);
    expectRemaining("4/4");
    branch(0);
    CHECK(effectiveDraw(naturalDraw) == naturalDraw);
    expectRemaining("3/4"); // original natural match counts exactly once
    slot(1, 3);
    CHECK(scalarWeapon(safiPool, effectiveDraw(nonmatchingDraw)).id == 104);
    expectRemaining("2/4");
    slot(2, 3);
    CHECK(pre() == kMhwRngActionFilterVanilla);
    draw.callFlags |= kMhwRngDrawFlagCanModify | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw |
                      kMhwRngDrawFlagOverridden;
    hooks.postFn(&draw, &decision, hooks.userData);
    expectRemaining("2/4");
    uiLang = "en-US";
    event.eventKind = kMhwRngEventLanguageChanged;
    lifecycle(&event, lifecycleData);
    expectRemaining("remaining 2/4");
    CHECK(has("another modifier"));
    run({"help"});
    CHECK(has("safi next gs --count 3") && has("safi next gs 251 --count 3") && has("Recipe first"));
    for (auto& line : logLines) {
        CHECK(line.find("配方") == std::string::npos && line.find("锁") == std::string::npos &&
              line.find("武器") == std::string::npos);
    }
    run({"safi", "next", "sns", "--count", "0"});
    CHECK(has("positive integer"));
    uiLang = "ja";
    run({"help"});
    CHECK(has("Recipe first"));
    uiLang = "zh-CN";
    event.eventKind = kMhwRngEventLanguageChanged;
    lifecycle(&event, lifecycleData);
    expectRemaining("剩余 2/4");
    slot(0, 2);
    CHECK(scalarWeapon(safiPool, effectiveDraw(nonmatchingDraw)).id == 104);
    expectRemaining("1/4");
    CHECK(post(nonmatchingDraw) == kMhwRngActionContinue);
    expectRemaining("1/4"); // duplicate post
    slot(1, 2);
    CHECK(scalarWeapon(safiPool, effectiveDraw(nonmatchingDraw)).id == 104);
    expectRemaining("0/4");
    CHECK(has("已完成"));
    CHECK(effectiveDraw(nonmatchingDraw) == nonmatchingDraw);
    slot(0, 3);
    run({"safi", "next", "sns", "--count=2"});
    CHECK(scalarWeapon(safiPool, effectiveDraw(nonmatchingDraw)).type == 1);
    expectRemaining("1/2");
    run({"safi", "next", "sns", "104", "--count", "3"});
    CHECK(pre() == kMhwRngActionFilterVanilla);
    run({"off"});
    CHECK(post(nonmatchingDraw) == kMhwRngActionContinue);
    CHECK(effectiveDraw(nonmatchingDraw) == nonmatchingDraw);
    run({"safi", "next", "sns", "104", "--count", "2"});
    CHECK(pre() == kMhwRngActionFilterVanilla);
    run({"safi", "next", "sns", "104", "--count", "5"});
    CHECK(post(nonmatchingDraw) == kMhwRngActionContinue);
    expectRemaining("5/5"); // stale post
    event.eventKind = kMhwRngEventEngineMode;
    event.engineMode = 1;
    lifecycle(&event, lifecycleData);
    CHECK(effectiveDraw(nonmatchingDraw) == nonmatchingDraw);
    // A staged old CLI preflight must not arm after off or a newer successful preflight.
    {
        rule::RuleBook bk;
        auto old = bk.snapshot().epoch;
        rule::TargetRule x{};
        x.total = 2;
        x.mask = 1;
        bk.reset();
        CHECK(!bk.arm(old, x));
        old = bk.snapshot().epoch;
        CHECK(bk.arm(old, x));
        CHECK(!bk.arm(old, x));
        CHECK(bk.snapshot().rule.remaining == 2);
    }
}

void DllScenarios::testConcurrentSlotsAndCompletion() { // Synchronize 8 real pre/post callbacks at the
                                                        // last 4
    // remaining slots; all use independent local RNGs.
    run({"safi", "next", "sns", "104", "--count", "4"});
    std::atomic<int> waiting{0}, go{0}, overridden{0}, accepted{0};
    std::vector<std::thread> threads;
    for (int j = 0; j < 8; ++j) {
        threads.emplace_back([&]() {
            alignas(16) unsigned char fakeStack[128]{};
            auto r = registers;
            r.callerRsp = Address(fakeStack);
            auto x = draw;
            x.rngInstance = r.callerRsp + 0x38;
            x.callerRegs = &r;
            x.callFlags = kMhwRngDrawFlagHasRegs;
            MhwRngHookDecision d{};
            hooks.preFn(&x, &d, hooks.userData);
            if (d.action == kMhwRngActionFilterVanilla) {
                ++accepted;
            }
            ++waiting;
            while (!go.load()) {
                std::this_thread::yield();
            }
            x.finalValue0 = x.vanillaValue0 = nonmatchingDraw;
            x.callFlags |=
                kMhwRngDrawFlagCanModify | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw;
            hooks.postFn(&x, &d, hooks.userData);
            if (d.action == kMhwRngActionReturnValue && scalarWeapon(safiPool, d.value0).id == 104) {
                ++overridden;
            }
        });
    }
    while (waiting.load() < 8) {
        std::this_thread::yield();
    }
    go = 1;
    for (auto& th : threads) {
        th.join();
    }
    CHECK(accepted == 8 && overridden == 4);
    expectRemaining("0/4");
    run({"safi", "next", "sns", "--count", "4294967295"});
    expectRemaining("4294967295/4294967295");
    run({"off"});
    CHECK(completion);
    std::vector<std::string> cand;
    auto sink = [](const char* s, void* p) { static_cast<std::vector<std::string>*>(p)->push_back(s); };
    completion("wmeld", 0, nullptr, "", sink, &cand, completerData);
    CHECK(std::find(cand.begin(), cand.end(), "kt") != cand.end() &&
          std::find(cand.begin(), cand.end(), "next") == cand.end());
    const char* args4[] = {"safi", "next", "gs", "251"};
    cand.clear();
    completion("wmeld", 4, args4, "", sink, &cand, completerData);
    CHECK(cand.size() == 1 && cand[0] == "--count");
}

void DllScenarios::testKulveAndWatch() { // If only one KT subrecipe is verified, the merged request can
                                         // arm only
                                         // that subrecipe.
    for (UInt32 g = 0; g < 5; ++g) {
        put(at(kulveTables.grade.rows[2]) + KulveLayout.gradeWeightsOffset + 4 * g, UInt32(g == 1));
    }
    put(at(kulveTables.weapon.rows[0]) + KulveLayout.weaponWeightsOffset + 4, 3u);
    run({"kt", "list", "sns"});
    CHECK(has("104") && has("[kt1]") && !has("[kt1+kt2]"));
    run({"kt", "next", "sns", "104", "--count", "2"});
    CHECK(message.find("仅 kt1") != std::string::npos);
    branch(2);
    CHECK(effectiveDraw(70) == 70);
    expectRemaining("2/2");
    branch(1);
    CHECK(scalarWeapon(samplePool(5), effectiveDraw(70)).id == 104);
    expectRemaining("1/2");
    run({"off"});
    run({"kt2", "list", "gs"});
    CHECK(message.find("100") != std::string::npos);
    branch(0);
    run({"safi", "watch"});
    draw.callFlags = kMhwRngDrawFlagHasRegs | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw;
    draw.vanillaValue0 = draw.finalValue0 = 11;
    observe(&draw, observerData);
    run({"status"});
    CHECK(message.find(std::to_string(scalarWeapon(samplePool(15), 11).id)) != std::string::npos);
}

void DllScenarios::testBilingualCommandSurface() {
    // Execute on each loaded DLL, rather than reproducing its parser or translated text in the
    // host.
    branch(1);
    for (const char* language : {"zh-CN", "en-US"}) {
        uiLang = language;
        for (const char* recipe : {"safi", "kt", "kt1", "kt2"}) {
            run({recipe});
            run({recipe, "help"});
            run({recipe, "list"});
            run({recipe, "list", "sns"});
            run({recipe, "list", "hbg"});
            run({recipe, "list", "sns", "400"});
            run({recipe, "next", "sns", "104", "--count", "3"});
            run({"status"});
            run({recipe, "next", "sns", "9999"});
            run({"status"});
            run({recipe, "watch"});
            run({"status"});
            run({"off"});
        }
        run({"help"});
        run({"next", "safi", "gs"});
        run({"safi", "invalid"});
        run({"safi", "list", "unknown"});
        run({"safi", "list", "gs", "0"});
        run({"safi", "next", "gs", "wrong-id"});
        run({"safi", "next", "gs", "--count", "0"});
        engineMode = 0;
        run({"safi", "next", "gs"});
        run({"safi", "watch"});
        engineMode = kMhwRngModeSelective;
        run({"safi", "next", "sns", "104"});
        CHECK(pre() == kMhwRngActionContinue); // currently selected recipe is kt1
        branch(0);
        CHECK(scalarWeapon(safiPool, effectiveDraw(nonmatchingDraw)).id == 104);
        run({"status"});
        run({"off"});
        branch(1);
    }
    uiLang = "zh-CN";
    branch(0);
}

void DllScenarios::testTeardownAndNumericFallback() {
    arm();
    put(at(safiTables.weapon.rows[0]), Address(0));
    CHECK(pre() == kMhwRngActionFilterVanilla);
    CHECK(post(5) == kMhwRngActionContinue);
    CHECK(pre() == kMhwRngActionFilterVanilla);
    run({"off"});
    stop();
    CHECK(slotHookRemoved && lifecycleRemoved &&
          observerRemoved); // Optional name-layout fingerprint failure must not disable existing
                            // control.
    *reinterpret_cast<unsigned char*>(base + nameFingerprints[0].rva) ^= 1;
    CHECK(!matchesNameLayout(base, end) && matchesGameBuild(base, end));
    CHECK(init(&hostApi, 4));
    run({"kt1", "list", "sns"});
    CHECK(message == "104");
    branch(1);
    run({"kt1", "next", "sns", "104"});
    CHECK(pre() == kMhwRngActionFilterVanilla);
    stop();
    FreeLibrary(dll);
    VirtualFree(reinterpret_cast<void*>(base), 0, MEM_RELEASE);
}

void runDllScenarios() {
    DllScenarios fixture;
    fixture.initializeHost();
    fixture.testLabelsAndPages();
    fixture.initializeDraw();
    fixture.testScopeAndTargets();
    fixture.testCountsAndLanguages();
    fixture.testConcurrentSlotsAndCompletion();
    fixture.testKulveAndWatch();
    fixture.testBilingualCommandSurface();
    fixture.testTeardownAndNumericFallback();
}
} // namespace wm::test
