#include "damage.h"
#include "enemies.h"
#include "guest.h"
#include "heroes.h"

namespace DkImpl {

namespace {

int OnHitPointDec(WcCpu* cpu, const WcHookCall* call, void*) {
    const uint32_t hitPoint = call->args[0];
    const int amount = static_cast<int>(call->args[1]);
    int result = amount;
    if (HeroSlot* h = HeroOfHitPoint(hitPoint)) result = HeroDamage(h, amount);
    else if (EnemySlot* e = EnemyOfHitPoint(hitPoint)) result = EnemyDamage(e, amount);
    if (result == amount) return 1;
    if (result <= 0) return 0;
    api->gpr_set(cpu, 4, static_cast<uint32_t>(result));
    return 1;
}

int OnHitPointDecAfter(WcCpu*, const WcHookCall* call, void*) {
    if (EnemySlot* e = EnemyOfHitPoint(call->args[0])) EnemyHitPointChanged(e);
    return 1;
}

} // namespace

bool AddDamageHooks() {
    return AddHooks({
        {Game::HitPoint::dec, WC_HOOK_PRE, OnHitPointDec},
        {Game::HitPoint::dec, WC_HOOK_POST, OnHitPointDecAfter},
    });
}

} // namespace DkImpl
