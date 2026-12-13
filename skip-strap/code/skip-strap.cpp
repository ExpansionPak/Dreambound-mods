#include "wc_mod_api.h"

#include <cstdint>

namespace {

// scn::strap::SceneStrap
constexpr uint32_t kIsSceneEnd = 0x80658304;
constexpr uint32_t kDraw = 0x8065828C;
// gfx::RenderSetting copy clear color, rgba
constexpr uint32_t kClearColor = 0x808C52C0;
constexpr uint32_t kBlack = 0x000000FF;
constexpr uint32_t kPreloaded = 832;
// 0.1s at 60
constexpr uint32_t kHoldCalls = 6;

const WcModApi* api = nullptr;
bool logged = false;
uint32_t scene = 0;
uint32_t held = 0;
bool cleared = false;
uint32_t savedClear = 0;

int OnIsSceneEnd(WcCpu* cpu, const WcHookCall* call, void*)
{
    uint8_t preloaded = 0;
    if (!api->read8(call->args[0] + kPreloaded, &preloaded) || !preloaded) return 1;
    if (scene != call->args[0]) {
        scene = call->args[0];
        held = 0;
    }
    if (held < kHoldCalls) {
        ++held;
        return 1;
    }
    if (!logged) {
        logged = true;
        api->log("skip-strap", "strap screen skipped");
    }
    if (cleared) {
        api->write32(kClearColor, savedClear);
        cleared = false;
    }
    api->gpr_set(cpu, 3, 1);
    return 0;
}

int OnDraw(WcCpu*, const WcHookCall*, void*)
{
    if (!cleared && api->read32(kClearColor, &savedClear)) {
        api->write32(kClearColor, kBlack);
        cleared = true;
    }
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
    if (!api->hook_add(kDraw, WC_HOOK_PRE, OnDraw, nullptr, 0)) {
        api->log("skip-strap", "draw hook rejected");
    }
    return 0;
}
