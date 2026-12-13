#include "enemies.h"
#include "events.h"
#include "guest.h"
#include "kind_table.h"

#include <array>

namespace DkImpl {

namespace {

std::array<EnemySlot, DK_MAX_ENEMIES> g_enemies{};
Listeners g_spawn{}, g_despawn{}, g_action{}, g_damage{}, g_defeat{};

struct Layout {
    uint32_t location;
    uint32_t hitPoint;
    uint32_t stateChanger;
};

constexpr Layout kEnemyLayout{Game::Enemy::location, Game::Enemy::hitPoint, Game::Enemy::stateChanger};
constexpr Layout kBossLayout{Game::Boss::location, Game::Boss::hitPoint, Game::Boss::stateChanger};

const Layout& LayoutOf(const EnemySlot& e) {
    return e.boss ? kBossLayout : kEnemyLayout;
}

EnemySlot* Slot(int id) {
    return id >= 0 && id < DK_MAX_ENEMIES && g_enemies[id].addr ? &g_enemies[id] : nullptr;
}

int ReadHp(const EnemySlot& e, uint32_t field) {
    const uint32_t hp = ScopedMember(e.addr, LayoutOf(e).hitPoint);
    return hp ? static_cast<int>(Read32(hp + field)) : -1;
}

void Track(uint32_t addr, bool boss, int kind) {
    for (auto& e : g_enemies) {
        if (e.addr) continue;
        e = {addr, boss, kind, nullptr, -1, false, false};
        Emit<DkHeroFn>(g_spawn, EnemyId(&e));
        return;
    }
    api->log("dreamkit", "too many enemies");
}

int OnEnemyCtor(WcCpu*, const WcHookCall* call, void*) {
    Track(call->args[0], false, static_cast<int>(Read32(call->args[3] + Game::EnemyDesc::kind)));
    return 1;
}

int OnBossCtor(WcCpu*, const WcHookCall* call, void*) {
    Track(call->args[0], true, static_cast<int>(Read32(call->args[3] + Game::BossDesc::kind)));
    return 1;
}

int OnDtor(WcCpu*, const WcHookCall* call, void*) {
    if (EnemySlot* e = FindEnemy(call->args[0])) {
        Emit<DkHeroFn>(g_despawn, EnemyId(e));
        e->addr = 0;
    }
    return 1;
}

int OnProcMove(WcCpu* cpu, const WcHookCall* call, void*) {
    EnemySlot* e = FindEnemy(call->args[0]);
    if (!e) return 1;
    if (e->setHp >= 0) {
        const uint32_t hp = ScopedMember(e->addr, LayoutOf(*e).hitPoint);
        if (hp) Call(cpu, Game::HitPoint::set, {hp, static_cast<uint32_t>(e->setHp)});
        e->setHp = -1;
    }
    if (e->defeat) {
        e->defeat = false;
        if (!e->boss) Call(cpu, Game::Enemy::deadWithEffect, {e->addr});
    }
    return 1;
}

} // namespace

EnemySlot* FindEnemy(uint32_t addr) {
    for (auto& e : g_enemies) {
        if (addr && e.addr == addr) return &e;
    }
    return nullptr;
}

EnemySlot* EnemyOfChanger(uint32_t changer, bool boss) {
    for (auto& e : g_enemies) {
        if (e.addr && e.boss == boss && ScopedMember(e.addr, LayoutOf(e).stateChanger) == changer) return &e;
    }
    return nullptr;
}

EnemySlot* EnemyOfHitPoint(uint32_t hitPoint) {
    for (auto& e : g_enemies) {
        if (e.addr && ScopedMember(e.addr, LayoutOf(e).hitPoint) == hitPoint) return &e;
    }
    return nullptr;
}

int EnemyId(const EnemySlot* e) {
    return static_cast<int>(e - g_enemies.data());
}

void EmitEnemyAction(EnemySlot* e, const char* action) {
    const char* was = e->action;
    e->action = action;
    if (action && action != was) Emit<DkActionFn>(g_action, EnemyId(e), action, was);
}

int EnemyDamage(EnemySlot* e, int amount) {
    for (const auto& l : g_damage) {
        if (!l.fn) break;
        amount = reinterpret_cast<DkDamageFn>(l.fn)(EnemyId(e), amount, l.user);
    }
    return amount;
}

void EnemyHitPointChanged(EnemySlot* e) {
    if (e->defeated || ReadHp(*e, Game::HitPoint::now) != 0) return;
    e->defeated = true;
    Emit<DkHeroFn>(g_defeat, EnemyId(e));
}

bool AddEnemyHooks() {
    return AddHooks({
        {Game::Enemy::ctor, WC_HOOK_POST, OnEnemyCtor},
        {Game::Enemy::dtor, WC_HOOK_PRE, OnDtor},
        {Game::Enemy::procMove, WC_HOOK_PRE, OnProcMove},
        {Game::Boss::ctor, WC_HOOK_POST, OnBossCtor},
        {Game::Boss::dtor, WC_HOOK_PRE, OnDtor},
        {Game::Boss::procMove, WC_HOOK_PRE, OnProcMove},
    });
}

int EnemyExists(int id) { return Slot(id) != nullptr; }

int EnemyIsBoss(int id) {
    const EnemySlot* e = Slot(id);
    return e && e->boss;
}

int EnemyKind(int id) {
    const EnemySlot* e = Slot(id);
    return e ? e->kind : -1;
}

const char* EnemyKindName(int kind, int boss) {
    if (boss) return kind >= 0 && kind < kBossKindCount ? kBossNames[kind] : nullptr;
    return kind >= 0 && kind < kEnemyKindCount ? kEnemyNames[kind] : nullptr;
}

const char* EnemyKindGameName(int kind, int boss) {
    if (boss) return kind >= 0 && kind < kBossKindCount ? kBossGameNames[kind] : nullptr;
    return kind >= 0 && kind < kEnemyKindCount ? kEnemyGameNames[kind] : nullptr;
}

const char* EnemyGameName(int id) {
    const EnemySlot* e = Slot(id);
    return e ? EnemyKindGameName(e->kind, e->boss) : nullptr;
}

const char* EnemyName(int id) {
    const EnemySlot* e = Slot(id);
    return e ? EnemyKindName(e->kind, e->boss) : nullptr;
}

int EnemyPosition(int id, DkVec3* out) {
    const EnemySlot* e = Slot(id);
    const uint32_t location = e ? ScopedMember(e->addr, LayoutOf(*e).location) : 0;
    return location && out ? ReadVec(location + Game::Location::pos, out) : 0;
}

int EnemySetPosition(int id, const DkVec3* in) {
    const EnemySlot* e = Slot(id);
    const uint32_t location = e ? ScopedMember(e->addr, LayoutOf(*e).location) : 0;
    if (!location || !in) return 0;
    const uint32_t pos = location + Game::Location::pos;
    api->writef32(pos, in->x);
    api->writef32(pos + 4, in->y);
    api->writef32(pos + 8, in->z);
    return 1;
}

const char* EnemyAction(int id) {
    const EnemySlot* e = Slot(id);
    return e ? e->action : nullptr;
}

int EnemyAbility(int id) {
    const EnemySlot* e = Slot(id);
    return e && !e->boss ? static_cast<int>(Read32(e->addr + Game::Enemy::abilityKind)) : -1;
}

int EnemyHp(int id) {
    const EnemySlot* e = Slot(id);
    return e ? ReadHp(*e, Game::HitPoint::now) : -1;
}

int EnemyHpMax(int id) {
    const EnemySlot* e = Slot(id);
    return e ? ReadHp(*e, Game::HitPoint::max) : -1;
}

int EnemySetHp(int id, int hp) {
    EnemySlot* e = Slot(id);
    if (!e || hp < 0) return 0;
    e->setHp = hp;
    return 1;
}

int EnemyDefeat(int id) {
    EnemySlot* e = Slot(id);
    if (!e || e->boss) return 0;
    e->defeat = true;
    return 1;
}

int EnemyCount() {
    int n = 0;
    for (const auto& e : g_enemies) n += e.addr != 0;
    return n;
}

int OnEnemySpawn(DkHeroFn fn, void* user) { return Listen(g_spawn, fn, user); }
int OnEnemyDespawn(DkHeroFn fn, void* user) { return Listen(g_despawn, fn, user); }
int OnEnemyAction(DkActionFn fn, void* user) { return Listen(g_action, fn, user); }
int OnEnemyDamage(DkDamageFn fn, void* user) { return Listen(g_damage, fn, user); }
int OnEnemyDefeat(DkHeroFn fn, void* user) { return Listen(g_defeat, fn, user); }

} // namespace DkImpl
