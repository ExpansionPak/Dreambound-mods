#pragma once
#include "dreamkit_abi.h"

#include <cstdint>

namespace DkImpl {

struct EnemySlot {
    uint32_t addr;
    bool boss;
    int kind;
    const char* action;
    int setHp;
    bool defeat;
    bool defeated;
};

EnemySlot* FindEnemy(uint32_t addr);
EnemySlot* EnemyOfChanger(uint32_t changer, bool boss);
EnemySlot* EnemyOfHitPoint(uint32_t hitPoint);
int EnemyId(const EnemySlot* e);
void EmitEnemyAction(EnemySlot* e, const char* action);
int EnemyDamage(EnemySlot* e, int amount);
void EnemyHitPointChanged(EnemySlot* e);
bool AddEnemyHooks();

int EnemyExists(int id);
int EnemyIsBoss(int id);
int EnemyKind(int id);
const char* EnemyName(int id);
const char* EnemyKindName(int kind, int boss);
const char* EnemyKindGameName(int kind, int boss);
const char* EnemyGameName(int id);
int EnemyPosition(int id, DkVec3* out);
int EnemySetPosition(int id, const DkVec3* in);
const char* EnemyAction(int id);
int EnemyAbility(int id);
int EnemyHp(int id);
int EnemyHpMax(int id);
int EnemySetHp(int id, int hp);
int EnemyDefeat(int id);
int EnemyCount();
int OnEnemySpawn(DkHeroFn fn, void* user);
int OnEnemyDespawn(DkHeroFn fn, void* user);
int OnEnemyAction(DkActionFn fn, void* user);
int OnEnemyDamage(DkDamageFn fn, void* user);
int OnEnemyDefeat(DkHeroFn fn, void* user);

} // namespace DkImpl
