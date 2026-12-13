#pragma once

#include <cstdint>

void ModMain();

namespace Dk {

constexpr int MaxHeroes = 8;
constexpr int MaxEnemies = 128;
constexpr int MaxItems = 128;

enum class Kind {
    KirbyPink,
    KirbyYellow,
    KirbyBlue,
    KirbyGreen,
    MetaKnight,
    Dedede,
    WaddleDee,
};

enum class Ability {
    None,
    Sword, Cutter, Leaf, Whip, Fire, Needle, Beam, Spark, Stone, Sleep,
    Parasol, Water, HighJump, Tornado, Bomb, Spear, Hammer, Ice, Wing, Ninja,
    Fighter, Crash, Mike, Landia,
    UltraSword, MonsterFlame, FlareBeam, GrandHammer, SnowBowl,
    Meta = 32, Dedede = 33, Dee = 34,
};

namespace Button {
constexpr uint32_t Up = 1u << 0;
constexpr uint32_t Down = 1u << 1;
constexpr uint32_t Left = 1u << 2;
constexpr uint32_t Right = 1u << 3;
constexpr uint32_t Two = 1u << 4;
constexpr uint32_t One = 1u << 5;
constexpr uint32_t A = 3u << 6;
constexpr uint32_t Minus = 1u << 8;
constexpr uint32_t B = 1u << 9;
} // namespace Button

struct Vec3 {
    float x, y, z;
};

void Log(const char* format, ...);
const char* ModFolder();

void Export(const char* name, void* thing);
void* Import(const char* name);

bool HeroExists(int slot);
int HeroPlayer(int slot);
Kind HeroKind(int slot);
const char* KindName(Kind kind);

Vec3 Position(int slot);
void SetPosition(int slot, Vec3 position);
Vec3 Velocity(int slot);
float Speed();
void SetSpeed(float multiplier);
float Jump();
void SetJump(float multiplier);

const char* Action(int slot);
int ActionCount();
const char* ActionName(int index);

Ability CurrentAbility(int slot);
const char* AbilityName(Ability ability);
void SetAbility(int slot, Ability ability);

int Hp(int slot);
int HpMax(int slot);
void SetHp(int slot, int hp);
void Damage(int slot, int amount);

uint32_t ButtonsHeld(int slot);
uint32_t ButtonsPressed(int slot);

int MapCount();
int MapCurrent();
const char* MapPath(int map);
const char* MapName(int map);
int MapFind(const char* path);
bool Warp(int map, int entrance = 0);
int WarpPending();

void OnSpawn(void (*fn)(int slot));
void OnDespawn(void (*fn)(int slot));
void OnAction(void (*fn)(int slot, const char* action, const char* previous));
void OnAbility(void (*fn)(int slot, Ability ability, Ability previous));
void OnHp(void (*fn)(int slot, int hp, int previous));
void OnMap(void (*fn)(int map, int previous));
void OnUpdate(void (*fn)());
void OnDamage(int (*fn)(int slot, int amount));
void OnFrame(void (*fn)());
void OnMainMenu(void (*fn)());

bool EnemyExists(int id);
bool EnemyIsBoss(int id);
int EnemyKind(int id);
const char* EnemyName(int id);
const char* EnemyKindName(int kind, bool boss = false);
const char* EnemyGameName(int id);
const char* EnemyKindGameName(int kind, bool boss = false);
int EnemyCount();
Vec3 EnemyPosition(int id);
void SetEnemyPosition(int id, Vec3 position);
const char* EnemyAction(int id);
Ability EnemyAbility(int id);
int EnemyHp(int id);
int EnemyHpMax(int id);
void SetEnemyHp(int id, int hp);
void DefeatEnemy(int id);

void OnEnemySpawn(void (*fn)(int id));
void OnEnemyDespawn(void (*fn)(int id));
void OnEnemyAction(void (*fn)(int id, const char* action, const char* previous));
void OnEnemyDamage(int (*fn)(int id, int amount));
void OnEnemyDefeat(void (*fn)(int id));

bool ItemExists(int id);
bool ItemIsCarry(int id);
int ItemKind(int id);
const char* ItemName(int id);
const char* ItemKindName(int kind, bool carry = false);
int ItemCount();
Vec3 ItemPosition(int id);
void SetItemPosition(int id, Vec3 position);
const char* ItemAction(int id);
int ItemHolder(int id);
void RemoveItem(int id);

void OnItemSpawn(void (*fn)(int id));
void OnItemDespawn(void (*fn)(int id));
void OnItemCollect(void (*fn)(int id, int slot));
void OnItemPickUp(void (*fn)(int id, int slot));
void OnItemDrop(void (*fn)(int id, int slot));

struct Presence {
    const char* details;
    const char* state;
    const char* largeImage;
    const char* largeText;
    uint32_t partySize;
    uint32_t partyMax;
};

void SetPresence(const Presence& presence);
void ClearPresence();

void AddMenu(const char* label, void (*draw)());

namespace Ui {
void Text(const char* format, ...);
void TextDim(const char* format, ...);
bool Button(const char* label);
bool Selectable(const char* label, bool selected);
bool Checkbox(const char* label, bool& value);
bool SliderInt(const char* label, int& value, int min, int max);
bool SliderFloat(const char* label, float& value, float min, float max);
bool InputText(const char* label, char* buffer, uint32_t size);
void Separator();
void SameLine();
bool BeginList(const char* id, float width, float height);
void EndList();
bool BeginMenu(const char* label);
void EndMenu();
void PushId(int id);
void PopId();
} // namespace Ui

} // namespace Dk
