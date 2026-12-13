#include "items.h"
#include "events.h"
#include "guest.h"
#include "heroes.h"

#include <array>

namespace DkImpl {

namespace {

std::array<ItemSlot, DK_MAX_ITEMS> g_items{};
Listeners g_spawn{}, g_despawn{}, g_collect{}, g_pickUp{}, g_drop{};
uint32_t g_catcher = 0;

const char* const kItemNames[] = {
    "Point Star", "1-Up", "Maxim Tomato", "Food", "Energy Sphere", "Invincible Candy", "Point Star (Medium)",
    "Point Star (Large)", "Ability Star", "Medal", "Point Star (Extra)", "Lor Part", "Super Ability Star",
    "Energy Sphere (Used)", "Energy Sphere (Empty)",
};

const char* const kCarryNames[] = {
    "Ability Star", "Key", "Maxim Tomato Box", "Candle", "Cracker", "Invisible Stone", "Balloon Bomb", "Step Shoe",
    "Prism Shield", "Carry Item 9", "Repair Part",
};

constexpr int kItemKindCount = static_cast<int>(sizeof(kItemNames) / sizeof(kItemNames[0]));
constexpr int kCarryKindCount = static_cast<int>(sizeof(kCarryNames) / sizeof(kCarryNames[0]));

ItemSlot* Slot(int id) {
    return id >= 0 && id < DK_MAX_ITEMS && g_items[id].addr ? &g_items[id] : nullptr;
}

ItemSlot* Find(uint32_t addr) {
    for (auto& i : g_items) {
        if (addr && i.addr == addr) return &i;
    }
    return nullptr;
}

int IdOf(const ItemSlot* i) {
    return static_cast<int>(i - g_items.data());
}

uint32_t LocationOf(const ItemSlot& i) {
    return ScopedMember(i.addr, i.carry ? Game::CarryItem::location : Game::Item::location);
}

int HeroWith(uint32_t member, uint32_t value) {
    for (int slot = 0; slot < DK_MAX_HEROES; ++slot) {
        const HeroSlot* h = SlotHero(slot);
        if (h && value && ScopedMember(h->addr, member) == value) return slot;
    }
    return -1;
}

void Track(uint32_t addr, bool carry) {
    for (auto& i : g_items) {
        if (i.addr) continue;
        const uint32_t kindAt = addr + (carry ? Game::CarryItem::kind : Game::Item::kind);
        i = {addr, carry, static_cast<int>(Read32(kindAt)), nullptr, -1, false};
        Emit<DkHeroFn>(g_spawn, IdOf(&i));
        return;
    }
    api->log("dreamkit", "too many items");
}

int OnItemCtor(WcCpu*, const WcHookCall* call, void*) {
    Track(call->args[0], false);
    return 1;
}

int OnCarryCtor(WcCpu*, const WcHookCall* call, void*) {
    Track(call->args[0], true);
    return 1;
}

int OnDtor(WcCpu*, const WcHookCall* call, void*) {
    if (ItemSlot* i = Find(call->args[0])) {
        Emit<DkHeroFn>(g_despawn, IdOf(i));
        i->addr = 0;
    }
    return 1;
}

int OnProcMove(WcCpu* cpu, const WcHookCall* call, void*) {
    ItemSlot* i = Find(call->args[0]);
    if (!i || !i->remove) return 1;
    i->remove = false;
    Call(cpu, i->carry ? Game::CarryItem::deadWithEffect : Game::Item::deadWithEffect, {i->addr});
    return 1;
}

int OnCatchCheck(WcCpu*, const WcHookCall* call, void*) {
    g_catcher = call->args[1];
    return 1;
}

int OnCatchCheckDone(WcCpu*, const WcHookCall*, void*) {
    g_catcher = 0;
    return 1;
}

int OnGotIt(WcCpu*, const WcHookCall* call, void*) {
    if (ItemSlot* i = Find(call->args[0])) {
        Emit<DkValueFn>(g_collect, IdOf(i), HeroWith(Game::Hero::itemCatcher, g_catcher), -1);
    }
    return 1;
}

int OnSetUser(WcCpu*, const WcHookCall* call, void*) {
    ItemSlot* i = Find(call->args[0]);
    if (!i) return 1;
    i->holder = HeroWith(Game::Hero::carryItemUser, call->args[1]);
    Emit<DkValueFn>(g_pickUp, IdOf(i), i->holder, -1);
    return 1;
}

int OnClearUser(WcCpu*, const WcHookCall* call, void*) {
    ItemSlot* i = Find(call->args[0]);
    if (!i || !Read32(i->addr + Game::CarryItem::user)) return 1;
    const int was = i->holder;
    i->holder = -1;
    Emit<DkValueFn>(g_drop, IdOf(i), was, -1);
    return 1;
}

} // namespace

ItemSlot* ItemOfChanger(uint32_t changer, bool carry) {
    for (auto& i : g_items) {
        if (!i.addr || i.carry != carry) continue;
        if (ScopedMember(i.addr, carry ? Game::CarryItem::stateChanger : Game::Item::stateChanger) == changer) return &i;
    }
    return nullptr;
}

void SetItemAction(ItemSlot* item, const char* action) {
    item->action = action;
}

bool AddItemHooks() {
    return AddHooks({
        {Game::Item::ctor, WC_HOOK_POST, OnItemCtor},
        {Game::Item::dtor, WC_HOOK_PRE, OnDtor},
        {Game::Item::procMove, WC_HOOK_PRE, OnProcMove},
        {Game::Item::setGotIt, WC_HOOK_PRE, OnGotIt},
        {Game::ItemManager::chkCatchItem, WC_HOOK_PRE, OnCatchCheck},
        {Game::ItemManager::chkCatchItem, WC_HOOK_POST, OnCatchCheckDone},
        {Game::CarryItem::ctor, WC_HOOK_POST, OnCarryCtor},
        {Game::CarryItem::dtor, WC_HOOK_PRE, OnDtor},
        {Game::CarryItem::procMove, WC_HOOK_PRE, OnProcMove},
        {Game::CarryItem::setUser, WC_HOOK_PRE, OnSetUser},
        {Game::CarryItem::clearUser, WC_HOOK_PRE, OnClearUser},
    });
}

int ItemExists(int id) { return Slot(id) != nullptr; }

int ItemIsCarry(int id) {
    const ItemSlot* i = Slot(id);
    return i && i->carry;
}

int ItemKind(int id) {
    const ItemSlot* i = Slot(id);
    return i ? i->kind : -1;
}

const char* ItemKindName(int kind, int carry) {
    if (carry) return kind >= 0 && kind < kCarryKindCount ? kCarryNames[kind] : nullptr;
    return kind >= 0 && kind < kItemKindCount ? kItemNames[kind] : nullptr;
}

const char* ItemName(int id) {
    const ItemSlot* i = Slot(id);
    return i ? ItemKindName(i->kind, i->carry) : nullptr;
}

int ItemCount() {
    int n = 0;
    for (const auto& i : g_items) n += i.addr != 0;
    return n;
}

int ItemPosition(int id, DkVec3* out) {
    const ItemSlot* i = Slot(id);
    const uint32_t location = i ? LocationOf(*i) : 0;
    return location && out ? ReadVec(location + Game::Location::pos, out) : 0;
}

int ItemSetPosition(int id, const DkVec3* in) {
    const ItemSlot* i = Slot(id);
    const uint32_t location = i ? LocationOf(*i) : 0;
    if (!location || !in) return 0;
    const uint32_t pos = location + Game::Location::pos;
    api->writef32(pos, in->x);
    api->writef32(pos + 4, in->y);
    api->writef32(pos + 8, in->z);
    return 1;
}

const char* ItemAction(int id) {
    const ItemSlot* i = Slot(id);
    return i ? i->action : nullptr;
}

int ItemHolder(int id) {
    const ItemSlot* i = Slot(id);
    return i && i->carry ? i->holder : -1;
}

int ItemRemove(int id) {
    ItemSlot* i = Slot(id);
    if (!i) return 0;
    i->remove = true;
    return 1;
}

int OnItemSpawn(DkHeroFn fn, void* user) { return Listen(g_spawn, fn, user); }
int OnItemDespawn(DkHeroFn fn, void* user) { return Listen(g_despawn, fn, user); }
int OnItemCollect(DkValueFn fn, void* user) { return Listen(g_collect, fn, user); }
int OnItemPickUp(DkValueFn fn, void* user) { return Listen(g_pickUp, fn, user); }
int OnItemDrop(DkValueFn fn, void* user) { return Listen(g_drop, fn, user); }

} // namespace DkImpl
