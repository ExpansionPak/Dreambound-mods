#pragma once
#include "dreamkit_abi.h"

#include <array>
#include <cstdint>

namespace DkImpl {

constexpr int kNoChange = -1;

struct HeroSlot {
    uint32_t addr;
    const char* action;
    int ability;
    int hp;
    int setAbility;
    int setHp;
    int damage;
};

extern std::array<HeroSlot, DK_MAX_HEROES> g_heroes;

HeroSlot* SlotHero(int slot);
HeroSlot* FindHero(uint32_t addr);
int SlotOf(const HeroSlot* h);
uint32_t HeroMove(int slot);
bool IsHeroMove(uint32_t move);
HeroSlot* HeroOfHitPoint(uint32_t hitPoint);
int HeroDamage(HeroSlot* h, int amount);
bool AddHeroHooks();

uint32_t Hero(int slot);
int HeroPlayer(int slot);
int HeroKind(int slot);
const char* KindName(int kind);
int Position(int slot, DkVec3* out);
int SetPosition(int slot, const DkVec3* in);
int Velocity(int slot, DkVec3* out);
int Ability(int slot);
const char* AbilityName(int ability);
int SetAbility(int slot, int ability);
int Hp(int slot);
int HpMax(int slot);
int SetHp(int slot, int hp);
int Damage(int slot, int amount);
uint32_t ButtonsHeld(int slot);
uint32_t ButtonsPressed(int slot);
int OnSpawn(DkHeroFn fn, void* user);
int OnDespawn(DkHeroFn fn, void* user);
int OnAbility(DkValueFn fn, void* user);
int OnHp(DkValueFn fn, void* user);
int OnDamage(DkDamageFn fn, void* user);

} // namespace DkImpl
