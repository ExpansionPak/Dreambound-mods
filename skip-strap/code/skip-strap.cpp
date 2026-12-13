#include "wc_mod_api.h"

#include <cstdint>

namespace {

// scn::strap::SceneStrap
constexpr uint32_t kIsSceneEnd = 0x80658304;
constexpr uint32_t kPreloaded = 832;

const WcModApi* api = nullptr;
bool logged = false;

int OnIsSceneEnd(WcCpu* cpu, const WcHookCall* call, void*)
{
    uint8_t preloaded = 0;
    if (!api->read8(call->args[0] + kPreloaded, &preloaded) || !preloaded) return 1;
    if (!logged) {
        logged = true;
        api->log("skip-strap", "strap screen skipped");
    }
    api->gpr_set(cpu, 3, 1);
    return 0;
}

} // namespace

extern "C" WC_MOD_EXPORT int wc_mod_init(const WcModApi* modApi, const WcModInfo*)
{
    api = modApi;
    if (!api->hook_add(kIsSceneEnd, WC_HOOK_PRE, OnIsSceneEnd, nullptr, 0)) {
        api->log("skip-strap", "hook rejected");
        return 1;
    }
    return 0;
}
