#include "heroes.h"
#include "events.h"
#include "dreamkit_game.h"
#include "guest.h"

namespace DkImpl {

std::array<HeroSlot, DK_MAX_HEROES> g_heroes{};

namespace {

Listeners g_spawn{}, g_despawn{}, g_ability{}, g_hp{}, g_damage{};

const char* const kKindNames[] = {
    "Kirby", "Yellow Kirby", "Blue Kirby", "Green Kirby", "Meta Knight", "King Dedede", "Waddle Dee",
};

const char* const kAbilityNames[DkAbilityCount] = {
    "None", "Sword", "Cutter", "Leaf", "Whip", "Fire", "Needle", "Beam", "Spark", "Stone", "Sleep",
    "Parasol", "Water", "Hi-Jump", "Tornado", "Bomb", "Spear", "Hammer", "Ice", "Wing", "Ninja",
    "Fighter", "Crash", "Mike", "Landia", "Ultra Sword", "Monster Flame", "Flare Beam", "Grand Hammer",
    "Snow Bowl", "Mike", "Mike", "Meta Knight", "King Dedede", "Waddle Dee",
};

int ReadHp(uint32_t hero, uint32_t field) {
    const uint32_t hp = ScopedMember(hero, Game::Hero::hitPoint);
    return hp ? static_cast<int>(Read32(hp + field)) : -1;
}

int ReadAbility(uint32_t hero) {
    const uint32_t manager = ScopedMember(hero, Game::Hero::abilityManager);
    return manager ? static_cast<int>(Read32(manager + Game::AbilityManager::kind)) : -1;
}

uint32_t HeroLocation(int slot) {
    const uint32_t move = HeroMove(slot);
    return move ? Read32(move + Game::Move::location) : 0;
}

uint32_t Buttons(int slot, uint32_t field) {
    const HeroSlot* h = SlotHero(slot);
    const uint32_t hid = h ? ScopedMember(h->addr, Game::Hero::hid) : 0;
    return hid ? Read32(hid + field) : 0;
}

void ApplySetHp(WcCpu* cpu, const HeroSlot& h, uint32_t value) {
    const uint32_t hp = ScopedMember(h.addr, Game::Hero::hitPoint);
    if (!hp) return;
    Call(cpu, Game::HitPoint::set, {hp, value});
    const uint32_t max = Read32(hp + Game::HitPoint::max);
    const uint32_t panel = Call(cpu, Game::Hero::infoHeroPanel, {h.addr});
    if (!panel || !max) return;
    const double was = api->fpr_get(cpu, 1);
    api->fpr_set(cpu, 1, static_cast<double>(Read32(hp + Game::HitPoint::now)) / max);
    Call(cpu, Game::HeroPanel::lifeSetRate, {panel});
    api->fpr_set(cpu, 1, was);
}

void ApplyQueued(WcCpu* cpu, HeroSlot& h) {
    if (h.setAbility != kNoChange) {
        const auto ability = static_cast<uint32_t>(h.setAbility);
        h.setAbility = kNoChange;
        Call(cpu, Game::Hero::changeAbilityEnf, {h.addr, ability});
    }
    if (h.damage > 0) {
        const auto amount = static_cast<uint32_t>(h.damage);
        h.damage = 0;
        Call(cpu, Game::Hero::setDamageDirect, {h.addr, amount, 0, 0});
    }
    if (h.setHp != kNoChange) {
        const auto value = static_cast<uint32_t>(h.setHp);
        h.setHp = kNoChange;
        ApplySetHp(cpu, h, value);
    }
}

void EmitChanges(HeroSlot& h) {
    if (const int ability = ReadAbility(h.addr); ability != h.ability) {
        const int was = h.ability;
        h.ability = ability;
        Emit<DkValueFn>(g_ability, SlotOf(&h), ability, was);
    }
    if (const int hp = ReadHp(h.addr, Game::HitPoint::now); hp != h.hp) {
        const int was = h.hp;
        h.hp = hp;
        Emit<DkValueFn>(g_hp, SlotOf(&h), hp, was);
    }
}

int OnHeroCtor(WcCpu*, const WcHookCall* call, void*) {
    const uint32_t hero = call->args[0];
    for (auto& h : g_heroes) {
        if (h.addr) continue;
        h = {hero, nullptr, ReadAbility(hero), ReadHp(hero, Game::HitPoint::now), kNoChange, kNoChange, 0};
        Emit<DkHeroFn>(g_spawn, SlotOf(&h));
        return 1;
    }
    api->log("dreamkit", "too many heroes");
    return 1;
}

int OnHeroDtor(WcCpu*, const WcHookCall* call, void*) {
    if (HeroSlot* h = FindHero(call->args[0])) {
        Emit<DkHeroFn>(g_despawn, SlotOf(h));
        h->addr = 0;
    }
    return 1;
}

int OnHeroProcMove(WcCpu* cpu, const WcHookCall* call, void*) {
    if (HeroSlot* h = FindHero(call->args[0])) {
        ApplyQueued(cpu, *h);
        EmitChanges(*h);
    }
    return 1;
}

} // namespace

HeroSlot* SlotHero(int slot) {
    return slot >= 0 && slot < DK_MAX_HEROES && g_heroes[slot].addr ? &g_heroes[slot] : nullptr;
}

HeroSlot* FindHero(uint32_t addr) {
    for (auto& h : g_heroes) {
        if (addr && h.addr == addr) return &h;
    }
    return nullptr;
}

int SlotOf(const HeroSlot* h) {
    return static_cast<int>(h - g_heroes.data());
}

uint32_t HeroMove(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? ScopedMember(h->addr, Game::Hero::move) : 0;
}

bool IsHeroMove(uint32_t move) {
    for (const auto& h : g_heroes) {
        if (h.addr && ScopedMember(h.addr, Game::Hero::move) == move) return true;
    }
    return false;
}

HeroSlot* HeroOfHitPoint(uint32_t hitPoint) {
    for (auto& h : g_heroes) {
        if (h.addr && ScopedMember(h.addr, Game::Hero::hitPoint) == hitPoint) return &h;
    }
    return nullptr;
}

int HeroDamage(HeroSlot* h, int amount) {
    for (const auto& l : g_damage) {
        if (!l.fn) break;
        amount = reinterpret_cast<DkDamageFn>(l.fn)(SlotOf(h), amount, l.user);
    }
    return amount;
}

bool AddHeroHooks() {
    return AddHooks({
        {Game::Hero::ctor, WC_HOOK_POST, OnHeroCtor},
        {Game::Hero::dtor, WC_HOOK_PRE, OnHeroDtor},
        {Game::Hero::procMove, WC_HOOK_PRE, OnHeroProcMove},
    });
}

uint32_t Hero(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? h->addr : 0;
}

int HeroPlayer(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? static_cast<int>(Read32(h->addr + Game::Hero::index)) : -1;
}

int HeroKind(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? static_cast<int>(Read32(h->addr + Game::Hero::kind)) : -1;
}

const char* KindName(int kind) {
    return kind >= 0 && kind <= DkWaddleDee ? kKindNames[kind] : nullptr;
}

int Position(int slot, DkVec3* out) {
    const uint32_t location = HeroLocation(slot);
    return location && out ? ReadVec(location + Game::Location::pos, out) : 0;
}

int SetPosition(int slot, const DkVec3* in) {
    const uint32_t location = HeroLocation(slot);
    if (!location || !in) return 0;
    const uint32_t pos = location + Game::Location::pos;
    api->writef32(pos, in->x);
    api->writef32(pos + 4, in->y);
    api->writef32(pos + 8, in->z);
    return 1;
}

int Velocity(int slot, DkVec3* out) {
    const uint32_t move = HeroMove(slot);
    return move && out ? ReadVec(move + Game::Move::velocity, out) : 0;
}

int Ability(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? ReadAbility(h->addr) : -1;
}

const char* AbilityName(int ability) {
    return ability >= 0 && ability < DkAbilityCount ? kAbilityNames[ability] : nullptr;
}

int SetAbility(int slot, int ability) {
    HeroSlot* h = SlotHero(slot);
    if (!h || ability < 0 || ability >= DkAbilityCount) return 0;
    h->setAbility = ability;
    return 1;
}

int Hp(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? ReadHp(h->addr, Game::HitPoint::now) : -1;
}

int HpMax(int slot) {
    const HeroSlot* h = SlotHero(slot);
    return h ? ReadHp(h->addr, Game::HitPoint::max) : -1;
}

int SetHp(int slot, int hp) {
    HeroSlot* h = SlotHero(slot);
    if (!h || hp < 0) return 0;
    h->setHp = hp;
    return 1;
}

int Damage(int slot, int amount) {
    HeroSlot* h = SlotHero(slot);
    if (!h || amount <= 0) return 0;
    h->damage += amount;
    return 1;
}

uint32_t ButtonsHeld(int slot) { return Buttons(slot, Game::Hid::hold); }
uint32_t ButtonsPressed(int slot) { return Buttons(slot, Game::Hid::trigger); }

int OnSpawn(DkHeroFn fn, void* user) { return Listen(g_spawn, fn, user); }
int OnDespawn(DkHeroFn fn, void* user) { return Listen(g_despawn, fn, user); }
int OnAbility(DkValueFn fn, void* user) { return Listen(g_ability, fn, user); }
int OnHp(DkValueFn fn, void* user) { return Listen(g_hp, fn, user); }
int OnDamage(DkDamageFn fn, void* user) { return Listen(g_damage, fn, user); }

} // namespace DkImpl
