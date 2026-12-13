#include "actions.h"
#include "action_table.h"
#include "enemies.h"
#include "events.h"
#include "guest.h"
#include "heroes.h"
#include "items.h"

namespace DkImpl {

namespace {

Listeners g_action{};

const char* ActionOf(const ActionEntry* table, int count, uint32_t vtable) {
    int lo = 0, hi = count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (table[mid].vtable == vtable) return table[mid].name;
        if (table[mid].vtable < vtable) lo = mid + 1;
        else hi = mid - 1;
    }
    return nullptr;
}

uint32_t CurrentState(uint32_t changer) {
    return Read32(Read32(changer + Game::StateChangerBase::currentState));
}

void HeroChanged(uint32_t changer) {
    const uint32_t callback = Read32(changer + Game::StateChangerBase::callback);
    HeroSlot* h = FindHero(Read32(callback + Game::StateCallback::hero));
    if (!h) return;
    const char* was = h->action;
    h->action = ActionOf(kHeroActions, kHeroActionCount, CurrentState(changer));
    if (h->action && h->action != was) Emit<DkActionFn>(g_action, SlotOf(h), h->action, was);
}

void EnemyChanged(uint32_t changer, bool boss) {
    EnemySlot* e = EnemyOfChanger(changer, boss);
    if (!e) return;
    const uint32_t state = CurrentState(changer);
    EmitEnemyAction(e, boss ? ActionOf(kBossActions, kBossActionCount, state)
                            : ActionOf(kEnemyActions, kEnemyActionCount, state));
}

void ItemChanged(uint32_t changer, bool carry) {
    ItemSlot* i = ItemOfChanger(changer, carry);
    if (!i) return;
    const uint32_t state = CurrentState(changer);
    SetItemAction(i, carry ? ActionOf(kCarryItemActions, kCarryItemActionCount, state)
                           : ActionOf(kItemActions, kItemActionCount, state));
}

int OnChangeState(WcCpu*, const WcHookCall* call, void*) {
    const uint32_t changer = call->args[0];
    switch (Read32(changer)) {
    case Game::StateChangerBase::heroVtable: HeroChanged(changer); break;
    case Game::StateChangerBase::enemyVtable: EnemyChanged(changer, false); break;
    case Game::StateChangerBase::bossVtable: EnemyChanged(changer, true); break;
    case Game::StateChangerBase::itemVtable: ItemChanged(changer, false); break;
    case Game::StateChangerBase::carryItemVtable: ItemChanged(changer, true); break;
    default: break;
    }
    return 1;
}

} // namespace

bool AddActionHooks() {
    return AddHooks({{Game::StateChangerBase::changeState, WC_HOOK_POST, OnChangeState}});
}

const char* Action(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? h->action : nullptr;
}

int ActionCount() { return kHeroActionCount; }

const char* ActionName(int index) {
    return index >= 0 && index < kHeroActionCount ? kHeroActions[index].name : nullptr;
}

int OnAction(DkActionFn fn, void* user) { return Listen(g_action, fn, user); }

} // namespace DkImpl
