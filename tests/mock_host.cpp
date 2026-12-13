#include "mock_host.h"
#include <iomanip>

namespace wm::test {
bool DllScenarios::has(const char* text) {
    return std::any_of(logLines.begin(), logLines.end(),
                       [&](const std::string& s) { return s.find(text) != std::string::npos; });
}

void DllScenarios::run(std::initializer_list<const char*> args) {
    if (transcript) {
        transcript << "command";
        for (auto arg : args) {
            transcript << " " << std::quoted(arg);
        }
        transcript << "\n";
    }
    logLines.clear();
    commandHandler(int(args.size()), args.begin(), "", commandData);
    for (const auto& line : logLines) {
        if (transcript) {
            transcript << "chat " << std::quoted(line) << "\n";
        }
    }
}

void DllScenarios::initializeHost() {
    base = Address(VirtualAlloc(nullptr, 0x5200000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    CHECK(base != 0);
    end = base + 0x5200000;
    wchar_t dump[32768];
    auto pathLength = GetEnvironmentVariableW(L"MHW_TEXT_BIN", dump, 32768);
    CHECK(pathLength && pathLength < 32768);
    std::ifstream raw(dump, std::ios::binary);
    CHECK(raw.good());
    for (auto s : controlFingerprints) {
        raw.seekg(s.rva - 0x1000);
        raw.read(reinterpret_cast<char*>(base + s.rva), s.length);
        CHECK(bool(raw));
    }
    for (auto s : nameFingerprints) {
        raw.seekg(s.rva - 0x1000);
        raw.read(reinterpret_cast<char*>(base + s.rva), s.length);
        CHECK(bool(raw));
    }
    CHECK(matchesNameLayout(base, end));
    CHECK(matchesGameBuild(base, end));
    wchar_t overridePath[32768]{};
    DWORD overrideLen = GetEnvironmentVariableW(L"WMELD_TEST_DLL", overridePath, 32768);
    CHECK(overrideLen < 32768);
    dll = LoadLibraryW(overrideLen ? overridePath : L"build\\rng_weapon_meld.dll");
    CHECK(dll);
    init = reinterpret_cast<Init>(GetProcAddress(dll, "MhwRngPlugin_Init"));
    stop = reinterpret_cast<Shutdown>(GetProcAddress(dll, "MhwRngPlugin_Shutdown"));
    auto info = reinterpret_cast<Info>(GetProcAddress(dll, "MhwRngPlugin_GetInfo"));
    CHECK(init && stop && info && !std::strcmp(info()->shortName, "weapon_meld"));
    hostApi.apiVersion = 3;
    hostApi.structSize = sizeof(hostApi);
    hostApi.exeBase = base;
    hostApi.exeEnd = end;
    hostApi.GetEngineMode = []() -> UInt32 { return engineMode; };
    hostApi.RegisterSlotHookEx = [](MhwRngPluginId, const MhwRngHookDesc* d) -> UInt32 {
        hooks = *d;
        return 1;
    };
    hostApi.UnregisterSlotHookHandle = [](MhwRngPluginId, UInt32) { slotHookRemoved = true; };
    hostApi.RegisterLifecycleHook = [](MhwRngPluginId, MhwRngLifecycleFn fn, void* data) -> UInt32 {
        lifecycleData = data;
        lifecycle = fn;
        return 2;
    };
    hostApi.UnregisterLifecycleHook = [](MhwRngPluginId, UInt32) { lifecycleRemoved = true; };
    hostApi.RegisterGlobalObserver = [](MhwRngPluginId, UInt32 r, UInt32 s, MhwRngObserverFn f,
                                        void* data) -> UInt32 {
        observerData = data;
        CHECK(r == MeldDrawReturnRva && s == (1u << kMhwRngSrcMtNrandPrivate));
        observe = f;
        return 3;
    };
    hostApi.UnregisterGlobalObserver = [](MhwRngPluginId, UInt32) { observerRemoved = true; };
    hostApi.GetLanguage = []() -> const char* { return uiLang; };
    hostApi.RegisterSubcommandCompleter = [](MhwRngPluginId, const char*, MhwRngSubcommandCompleteFn f,
                                             void* data) {
        completerData = data;
        completion = f;
        return true;
    };
    hostApi.ChatPrint = [](const char* s) {
        message = s;
        logLines.push_back(message);
    };
    hostApi.RegisterSubcommand = [](MhwRngPluginId, const char* n, const char*, const char*,
                                    MhwRngSubcommandFn f, void* data) {
        commandData = data;
        commandHandler = f;
        return std::strcmp(n, "wmeld") == 0;
    };
    auto fingerprintByte = base + controlFingerprints[0].rva;
    *reinterpret_cast<unsigned char*>(fingerprintByte) ^= 1;
    CHECK(!init(&hostApi, 4));
    *reinterpret_cast<unsigned char*>(fingerprintByte) ^= 1;
    CHECK(init(&hostApi, 4) && hooks.rva == MeldDrawReturnRva && hooks.preFn && hooks.postFn &&
          commandHandler && lifecycle && observe);
    safiTables.setup(base, SafiLayout, samplePool(15));
    kulveTables.setup(base, KulveLayout, samplePool(5));
    for (UInt32 j = 0; j < 3; ++j) {
        put(base + RecipeTableRva + 16 * j, 1000 + j);
    }
}

void DllScenarios::initializeDraw() {
    put(base + 0x51c46b8, at(oldSession));
    put(at(oldSession) + 0x258, at(channelA));
    put(at(oldSession) + 0x260, at(channelB));
    put(at(channelA) + 16, at(sessionA));
    put(at(channelB) + 16, at(sessionB));
    registers.rdi = registers.r14 = registers.r12 = at(ui);
    registers.callerRsp = at(stack);
    registers.callerRip = base + MeldDrawReturnRva;
    draw.structSize = sizeof(draw);
    draw.exeBase = base;
    draw.exeEnd = end;
    draw.callSiteRva = draw.origReturnRva = MeldDrawReturnRva;
    draw.sourceKind = kMhwRngSrcMtNrandPrivate;
    draw.rngInstance = at(stack) + 0x38;
    draw.callerRegs = &registers;
    put(at(ui) + 0x28f4, 6u);
    put(at(ui) + 0xa678, 3u);
}

UInt32 DllScenarios::pre() {
    draw.callFlags = kMhwRngDrawFlagHasRegs;
    decision = {};
    hooks.preFn(&draw, &decision, hooks.userData);
    if (transcript) {
        transcript << "pre " << decision.action << "\n";
    }
    return decision.action;
}

UInt32 DllScenarios::post(UInt32 seed) {
    draw.vanillaValue0 = draw.finalValue0 = seed;
    draw.callFlags |= kMhwRngDrawFlagCanModify | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw;
    decision = {};
    hooks.postFn(&draw, &decision, hooks.userData);
    if (transcript) {
        transcript << "post " << seed << " " << decision.action << " " << decision.value0 << "\n";
    }
    return decision.action;
}

void DllScenarios::branch(UInt32 b) {
    registers.r13 = b;
    registers.rbx = 1000 + b;
    put(at(ui) + 0x8858, b);
}

void DllScenarios::arm() {
    run({"safi", "next", "sns", "104"});
}

UInt32 DllScenarios::effectiveDraw(UInt32 raw) {
    auto p = pre();
    if (p == kMhwRngActionContinue) {
        return raw;
    }
    CHECK(p == kMhwRngActionFilterVanilla);
    return post(raw) == kMhwRngActionReturnValue ? decision.value0 : raw;
}

void DllScenarios::expectRemaining(const char* fraction) {
    run({"status"});
    CHECK(has(fraction));
}

void DllScenarios::slot(UInt32 i, UInt32 n) {
    registers.rbp = registers.r15 = i;
    registers.rsi = 2 * i;
    registers.r12 = registers.r14 = at(ui) + 16 * i;
    put(at(ui) + 0x8988, i);
    put(at(ui) + 0xa678, n);
}

} // namespace wm::test
