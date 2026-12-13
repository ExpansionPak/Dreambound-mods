#include "playground.h"
#include "dreamkit_game.h"
#include "guest.h"
#include "heroes.h"

namespace DkImpl {

namespace {

float g_speed = 1.0f;
float g_jump = 1.0f;
bool g_scaled = false;
uint32_t g_scaledMove = 0;
float g_velocity[3];

float ClampMultiplier(float v) {
    return v < 0.1f ? 0.1f : v > 5.0f ? 5.0f : v;
}

int OnUpdateLocationPre(WcCpu*, const WcHookCall* call, void*) {
    const uint32_t move = call->args[0];
    if ((g_speed == 1.0f && g_jump == 1.0f) || !IsHeroMove(move)) return 1;
    const uint32_t vel = move + Game::Move::velocity;
    for (int i = 0; i < 3; ++i) api->readf32(vel + i * 4, &g_velocity[i]);
    api->writef32(vel, g_velocity[0] * g_speed);
    if (g_velocity[1] > 0.0f) api->writef32(vel + 4, g_velocity[1] * g_jump);
    api->writef32(vel + 8, g_velocity[2] * g_speed);
    g_scaledMove = move;
    g_scaled = true;
    return 1;
}

int OnUpdateLocationPost(WcCpu*, const WcHookCall* call, void*) {
    if (!g_scaled || g_scaledMove != call->args[0]) return 1;
    for (int i = 0; i < 3; ++i) api->writef32(g_scaledMove + Game::Move::velocity + i * 4, g_velocity[i]);
    g_scaled = false;
    return 1;
}

} // namespace

bool AddPlaygroundHooks() {
    return AddHooks({
        {Game::Move::updateLocation, WC_HOOK_PRE, OnUpdateLocationPre},
        {Game::Move::updateLocation, WC_HOOK_POST, OnUpdateLocationPost},
    });
}

float Speed() { return g_speed; }
void SetSpeed(float v) { g_speed = ClampMultiplier(v); }
float Jump() { return g_jump; }
void SetJump(float v) { g_jump = ClampMultiplier(v); }

} // namespace DkImpl
