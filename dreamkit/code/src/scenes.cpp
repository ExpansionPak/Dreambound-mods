#include "scenes.h"
#include "events.h"
#include "guest.h"

namespace DkImpl {

namespace {

Listeners g_frame{}, g_mainMenu{};

int OnUpdateProcess(WcCpu*, const WcHookCall*, void*) {
    Emit<DkUpdateFn>(g_frame);
    return 1;
}

int OnModePanelCtor(WcCpu*, const WcHookCall*, void*) {
    Emit<DkUpdateFn>(g_mainMenu);
    return 1;
}

} // namespace

bool AddSceneHooks() {
    return AddHooks({
        {Game::AppImpl::updateProcess, WC_HOOK_PRE, OnUpdateProcess},
        {Game::ModePanel::ctor, WC_HOOK_POST, OnModePanelCtor},
    });
}

int OnFrame(DkUpdateFn fn, void* user) { return Listen(g_frame, fn, user); }
int OnMainMenu(DkUpdateFn fn, void* user) { return Listen(g_mainMenu, fn, user); }

} // namespace DkImpl
