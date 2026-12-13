#include "actions.h"
#include "action_table.h"
#include "damage.h"
#include "enemies.h"
#include "guest.h"
#include "heroes.h"
#include "items.h"
#include "maps.h"
#include "playground.h"
#include "scenes.h"

#include <cstdio>
#include <cstring>

namespace DkImpl {
namespace {

const DreamkitApi kExports{
    sizeof(DreamkitApi),
    Hero, HeroPlayer, HeroKind, KindName,
    Position, SetPosition, Velocity, Speed, SetSpeed, Jump, SetJump,
    Action, ActionCount, ActionName,
    Ability, AbilityName, SetAbility,
    Hp, HpMax, SetHp, Damage,
    ButtonsHeld, ButtonsPressed,
    OnSpawn, OnDespawn, OnAction, OnAbility, OnHp,
    MapCount, MapCurrent, MapPath, MapName, MapFind, Warp, WarpPending, OnMap, OnUpdate,
    OnDamage, OnFrame, OnMainMenu,
    EnemyExists, EnemyIsBoss, EnemyKind, EnemyName, EnemyKindName,
    EnemyPosition, EnemySetPosition, EnemyAction, EnemyAbility,
    EnemyHp, EnemyHpMax, EnemySetHp, EnemyDefeat, EnemyCount,
    OnEnemySpawn, OnEnemyDespawn, OnEnemyAction, OnEnemyDamage, OnEnemyDefeat,
    EnemyGameName, EnemyKindGameName,
    ItemExists, ItemIsCarry, ItemKind, ItemName, ItemKindName, ItemCount,
    ItemPosition, ItemSetPosition, ItemAction, ItemHolder, ItemRemove,
    OnItemSpawn, OnItemDespawn, OnItemCollect, OnItemPickUp, OnItemDrop,
};

} // namespace
} // namespace DkImpl

extern "C" WC_MOD_EXPORT int wc_mod_init(const WcModApi* modApi, const WcModInfo* info) {
    if (!modApi || !info || modApi->version < WC_MOD_API_VERSION || modApi->size < sizeof(WcModApi)) return 1;
    if (!info->game_id || std::strcmp(info->game_id, "SUKE01") != 0) return 2;
    DkImpl::api = modApi;
    if (!DkImpl::AddHeroHooks() || !DkImpl::AddActionHooks() || !DkImpl::AddPlaygroundHooks() || !DkImpl::AddMapHooks() ||
        !DkImpl::AddSceneHooks() || !DkImpl::AddEnemyHooks() || !DkImpl::AddDamageHooks() ||
        !DkImpl::AddItemHooks()) {
        DkImpl::api->log(info->id, "hook failed");
        return 3;
    }
    DkImpl::api->export_fn(info, DREAMKIT_API, const_cast<DreamkitApi*>(&DkImpl::kExports));
    char msg[96];
    std::snprintf(msg, sizeof(msg), "%d hero, %d enemy, %d boss, %d item actions, %d maps", DkImpl::kHeroActionCount,
                  DkImpl::kEnemyActionCount, DkImpl::kBossActionCount,
                  DkImpl::kItemActionCount + DkImpl::kCarryItemActionCount, DkImpl::MapCount());
    DkImpl::api->log(info->id, msg);
    return 0;
}
