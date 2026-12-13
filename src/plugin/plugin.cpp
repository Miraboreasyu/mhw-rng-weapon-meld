#include "weapon_meld/plugin/runtime.h"
#include "weapon_meld/game/native1523.h"
#include "weapon_meld/game/weapon_names.h"

namespace {
using namespace wm;
constexpr MhwRngPluginDescriptor Descriptor{kMhwRngApiVersion, "weapon_meld", "Weapon Meld", "0.4.0",
                                            "Pool-checked Safi and Kulve weapon targeting"};
enum class DetachReason { Shutdown, FailedRegistration };

struct Plugin {
    Runtime runtime;
    MhwRngPluginId owner = 0;
    MhwRngHookHandle draw = 0, lifecycle = 0, observer = 0;

    bool start(const MhwRngHostApi& host, MhwRngPluginId id) {
        runtime.host = &host;
        owner = id;
        runtime.hasNameLayout = matchesNameLayout(host.exeBase, host.exeEnd);
        runtime.rules.reset(true);
        MhwRngHookDesc hook{sizeof(hook), MeldDrawReturnRva, 0,       kMhwRngHookPre | kMhwRngHookPost,
                            beforeDraw,   afterDraw,         &runtime};
        draw = host.RegisterSlotHookEx(id, &hook);
        if (!draw) {
            return false;
        }
        observer = host.RegisterGlobalObserver(id, MeldDrawReturnRva, 1u << kMhwRngSrcMtNrandPrivate,
                                               observeDraw, &runtime);
        if (!observer) {
            return false;
        }
        lifecycle = host.RegisterLifecycleHook(id, onLifecycle, &runtime);
        if (!lifecycle ||
            !MhwRng_RegisterSubcommandBi(
                &host, id, "wmeld", "$rng wmeld help", "武器炼金：查配方，按类型或 ID 指定接下来几把",
                "Safi and Kulve melding: choose a weapon type, ID and count", onCommand, &runtime)) {
            return false;
        }
        MhwRng_RegisterPluginInfoBi(&host, id, "武器炼金", "Weapon Meld", "赤龙及绚辉武器生成控制",
                                    "Safi and Kulve weapon targeting");
        MhwRng_RegisterSubcommandCompleter(&host, id, "wmeld", completeCommand, &runtime);
        return true;
    }

    void detach(DetachReason reason) {
        const auto* host = runtime.host;
        if (host) {
            // Retain original host callback removal order on both teardown paths.
            if (reason == DetachReason::Shutdown && observer) {
                host->UnregisterGlobalObserver(owner, observer);
            }
            if (lifecycle) {
                host->UnregisterLifecycleHook(owner, lifecycle);
            }
            if (draw) {
                host->UnregisterSlotHookHandle(owner, draw);
            }
            if (reason == DetachReason::FailedRegistration && observer) {
                host->UnregisterGlobalObserver(owner, observer);
            }
        }
        draw = 0;
        lifecycle = 0;
        observer = 0;
        runtime.host = nullptr;
    }
};

Plugin plugin;

bool isSupportedHost(const MhwRngHostApi* host) {
    return host && host->apiVersion == kMhwRngApiVersion &&
           host->structSize >= offsetof(MhwRngHostApi, UnregisterLifecycleHook) +
                                   sizeof(host->UnregisterLifecycleHook) &&
           host->GetEngineMode && host->RegisterGlobalObserver && host->UnregisterGlobalObserver &&
           host->RegisterSlotHookEx && host->UnregisterSlotHookHandle && host->RegisterLifecycleHook &&
           host->UnregisterLifecycleHook && host->ChatPrint &&
           matchesGameBuild(host->exeBase, host->exeEnd);
}
} // namespace

MHW_RNG_PLUGIN_EXPORT const MhwRngPluginDescriptor* MhwRngPlugin_GetInfo() {
    return &Descriptor;
}

MHW_RNG_PLUGIN_EXPORT bool MhwRngPlugin_Init(const MhwRngHostApi* host, MhwRngPluginId owner) {
    if (!isSupportedHost(host)) {
        return false;
    }
    if (plugin.start(*host, owner)) {
        return true;
    }
    plugin.detach(DetachReason::FailedRegistration);
    return false;
}

MHW_RNG_PLUGIN_EXPORT void MhwRngPlugin_Shutdown() {
    plugin.runtime.rules.reset(true);
    plugin.detach(DetachReason::Shutdown);
}
