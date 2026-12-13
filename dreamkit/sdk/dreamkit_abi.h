#ifndef DREAMKIT_ABI_H
#define DREAMKIT_ABI_H
#include <stdint.h>

#define DREAMKIT_API "dreamkit.api"
#define DK_MAX_HEROES 8
#define DK_MAX_ENEMIES 128
#define DK_MAX_ITEMS 128

enum {
    DkKirbyPink = 0,
    DkKirbyYellow = 1,
    DkKirbyBlue = 2,
    DkKirbyGreen = 3,
    DkMetaKnight = 4,
    DkDedede = 5,
    DkWaddleDee = 6,
};

enum {
    DkAbilityNone = 0,
    DkAbilitySword, DkAbilityCutter, DkAbilityLeaf, DkAbilityWhip, DkAbilityFire,
    DkAbilityNeedle, DkAbilityBeam, DkAbilitySpark, DkAbilityStone, DkAbilitySleep,
    DkAbilityParasol, DkAbilityWater, DkAbilityHighJump, DkAbilityTornado, DkAbilityBomb,
    DkAbilitySpear, DkAbilityHammer, DkAbilityIce, DkAbilityWing, DkAbilityNinja,
    DkAbilityFighter, DkAbilityCrash, DkAbilityMike, DkAbilityLandia,
    DkAbilityUltraSword, DkAbilityMonsterFlame, DkAbilityFlareBeam, DkAbilityGrandHammer,
    DkAbilitySnowBowl,
    DkAbilityMeta = 32, DkAbilityDedede = 33, DkAbilityDee = 34,
    DkAbilityCount = 35,
};

enum {
    DkButtonUp = 1u << 0,
    DkButtonDown = 1u << 1,
    DkButtonLeft = 1u << 2,
    DkButtonRight = 1u << 3,
    DkButton2 = 1u << 4,
    DkButton1 = 1u << 5,
    DkButtonA = 3u << 6,
    DkButtonMinus = 1u << 8,
    DkButtonB = 1u << 9,
};

typedef struct DkVec3 {
    float x, y, z;
} DkVec3;

typedef void (*DkHeroFn)(int slot, void* user);
typedef void (*DkActionFn)(int slot, const char* action, const char* previous, void* user);
typedef void (*DkValueFn)(int slot, int value, int previous, void* user);
typedef void (*DkMapFn)(int map, int previous, void* user);
typedef void (*DkUpdateFn)(void* user);
typedef int (*DkDamageFn)(int slot, int amount, void* user);

typedef struct DreamkitApi {
    uint32_t size;

    uint32_t (*Hero)(int slot);
    int (*HeroPlayer)(int slot);
    int (*HeroKind)(int slot);
    const char* (*KindName)(int kind);

    int (*Position)(int slot, DkVec3* out);
    int (*SetPosition)(int slot, const DkVec3* in);
    int (*Velocity)(int slot, DkVec3* out);
    float (*Speed)(void);
    void (*SetSpeed)(float multiplier);
    float (*Jump)(void);
    void (*SetJump)(float multiplier);

    const char* (*Action)(int slot);
    int (*ActionCount)(void);
    const char* (*ActionName)(int index);

    int (*Ability)(int slot);
    const char* (*AbilityName)(int ability);
    int (*SetAbility)(int slot, int ability);

    int (*Hp)(int slot);
    int (*HpMax)(int slot);
    int (*SetHp)(int slot, int hp);
    int (*Damage)(int slot, int amount);

    uint32_t (*ButtonsHeld)(int slot);
    uint32_t (*ButtonsPressed)(int slot);

    int (*OnSpawn)(DkHeroFn fn, void* user);
    int (*OnDespawn)(DkHeroFn fn, void* user);
    int (*OnAction)(DkActionFn fn, void* user);
    int (*OnAbility)(DkValueFn fn, void* user);
    int (*OnHp)(DkValueFn fn, void* user);

    int (*MapCount)(void);
    int (*MapCurrent)(void);
    const char* (*MapPath)(int map);
    const char* (*MapName)(int map);
    int (*MapFind)(const char* path);
    int (*Warp)(int map, int entrance);
    int (*WarpPending)(void);
    int (*OnMap)(DkMapFn fn, void* user);
    int (*OnUpdate)(DkUpdateFn fn, void* user);

    int (*OnDamage)(DkDamageFn fn, void* user);
    int (*OnFrame)(DkUpdateFn fn, void* user);
    int (*OnMainMenu)(DkUpdateFn fn, void* user);

    int (*EnemyExists)(int id);
    int (*EnemyIsBoss)(int id);
    int (*EnemyKind)(int id);
    const char* (*EnemyName)(int id);
    const char* (*EnemyKindName)(int kind, int boss);
    int (*EnemyPosition)(int id, DkVec3* out);
    int (*EnemySetPosition)(int id, const DkVec3* in);
    const char* (*EnemyAction)(int id);
    int (*EnemyAbility)(int id);
    int (*EnemyHp)(int id);
    int (*EnemyHpMax)(int id);
    int (*EnemySetHp)(int id, int hp);
    int (*EnemyDefeat)(int id);
    int (*EnemyCount)(void);
    int (*OnEnemySpawn)(DkHeroFn fn, void* user);
    int (*OnEnemyDespawn)(DkHeroFn fn, void* user);
    int (*OnEnemyAction)(DkActionFn fn, void* user);
    int (*OnEnemyDamage)(DkDamageFn fn, void* user);
    int (*OnEnemyDefeat)(DkHeroFn fn, void* user);

    const char* (*EnemyGameName)(int id);
    const char* (*EnemyKindGameName)(int kind, int boss);

    int (*ItemExists)(int id);
    int (*ItemIsCarry)(int id);
    int (*ItemKind)(int id);
    const char* (*ItemName)(int id);
    const char* (*ItemKindName)(int kind, int carry);
    int (*ItemCount)(void);
    int (*ItemPosition)(int id, DkVec3* out);
    int (*ItemSetPosition)(int id, const DkVec3* in);
    const char* (*ItemAction)(int id);
    int (*ItemHolder)(int id);
    int (*ItemRemove)(int id);
    int (*OnItemSpawn)(DkHeroFn fn, void* user);
    int (*OnItemDespawn)(DkHeroFn fn, void* user);
    int (*OnItemCollect)(DkValueFn fn, void* user);
    int (*OnItemPickUp)(DkValueFn fn, void* user);
    int (*OnItemDrop)(DkValueFn fn, void* user);
} DreamkitApi;

#endif
