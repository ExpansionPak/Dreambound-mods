#include "dreamkit.h"
#include "dreamkit_hooks.h"
#include "dreamkit_abi.h"
#include "wc_mod_api.h"

#include <cstdarg>
#include <cstdio>

namespace {

const WcModApi* g_api = nullptr;
const WcModInfo* g_info = nullptr;
const DreamkitApi* g_kit = nullptr;
const WcUi* g_ui = nullptr;

WcCpu* Cpu(void* cpu) {
    return static_cast<WcCpu*>(cpu);
}

int HookTrampoline(WcCpu* cpu, const WcHookCall* call, void* user) {
    Dk::HookContext hook{cpu, call};
    return reinterpret_cast<Dk::HookFn>(user)(hook) ? 1 : 0;
}

bool AddHook(uint32_t address, int kind, Dk::HookFn fn) {
    return fn && g_api->hook_add_ex(g_info, address, kind, HookTrampoline, reinterpret_cast<void*>(fn), 0, 0) != 0;
}

template <typename Fn>
void* AsUser(Fn fn) {
    return reinterpret_cast<void*>(fn);
}

void SpawnTrampoline(int slot, void* user) {
    reinterpret_cast<void (*)(int)>(user)(slot);
}

void ActionTrampoline(int slot, const char* action, const char* previous, void* user) {
    reinterpret_cast<void (*)(int, const char*, const char*)>(user)(slot, action, previous);
}

void AbilityTrampoline(int slot, int ability, int previous, void* user) {
    reinterpret_cast<void (*)(int, Dk::Ability, Dk::Ability)>(user)(slot, static_cast<Dk::Ability>(ability),
                                                                       static_cast<Dk::Ability>(previous));
}

void PairTrampoline(int a, int b, int, void* user) {
    reinterpret_cast<void (*)(int, int)>(user)(a, b);
}

void ValueTrampoline(int slot, int value, int previous, void* user) {
    reinterpret_cast<void (*)(int, int, int)>(user)(slot, value, previous);
}

void MapTrampoline(int map, int previous, void* user) {
    reinterpret_cast<void (*)(int, int)>(user)(map, previous);
}

int DamageTrampoline(int slot, int amount, void* user) {
    return reinterpret_cast<int (*)(int, int)>(user)(slot, amount);
}

void UpdateTrampoline(void* user) {
    reinterpret_cast<void (*)()>(user)();
}

void MenuTrampoline(const WcUi* ui, void* user) {
    g_ui = ui;
    reinterpret_cast<void (*)()>(user)();
    g_ui = nullptr;
}

} // namespace

namespace Dk {

uint32_t HookContext::Arg(int index) const {
    return g_api->gpr_get(Cpu(cpu), 3 + index);
}

void HookContext::SetArg(int index, uint32_t value) {
    g_api->gpr_set(Cpu(cpu), 3 + index, value);
}

double HookContext::FloatArg(int index) const {
    return g_api->fpr_get(Cpu(cpu), 1 + index);
}

void HookContext::SetFloatArg(int index, double value) {
    g_api->fpr_set(Cpu(cpu), 1 + index, value);
}

uint32_t HookContext::Call(uint32_t function, std::initializer_list<uint32_t> args) {
    return g_api->call_guest(Cpu(cpu), function, args.begin(), static_cast<int>(args.size()));
}

bool HookBefore(uint32_t address, HookFn fn) { return AddHook(address, WC_HOOK_PRE, fn); }
bool HookAfter(uint32_t address, HookFn fn) { return AddHook(address, WC_HOOK_POST, fn); }

void Log(const char* format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    g_api->log(g_info->id, line);
}

const char* ModFolder() { return g_info->root; }

uint8_t Read8(uint32_t address) {
    uint8_t v = 0;
    g_api->read8(address, &v);
    return v;
}

uint16_t Read16(uint32_t address) {
    uint16_t v = 0;
    g_api->read16(address, &v);
    return v;
}

uint32_t Read32(uint32_t address) {
    uint32_t v = 0;
    g_api->read32(address, &v);
    return v;
}

float ReadFloat(uint32_t address) {
    float v = 0.0f;
    g_api->readf32(address, &v);
    return v;
}

void Write8(uint32_t address, uint8_t value) { g_api->write8(address, value); }
void Write16(uint32_t address, uint16_t value) { g_api->write16(address, value); }
void Write32(uint32_t address, uint32_t value) { g_api->write32(address, value); }
void WriteFloat(uint32_t address, float value) { g_api->writef32(address, value); }

void Export(const char* name, void* thing) { g_api->export_fn(g_info, name, thing); }
void* Import(const char* name) { return g_api->import_fn(name); }

bool HeroExists(int slot) { return g_kit && g_kit->Hero(slot) != 0; }
uint32_t HeroAddress(int slot) { return g_kit ? g_kit->Hero(slot) : 0; }
int HeroPlayer(int slot) { return g_kit ? g_kit->HeroPlayer(slot) : -1; }
Kind HeroKind(int slot) { return static_cast<Kind>(g_kit ? g_kit->HeroKind(slot) : -1); }
const char* KindName(Kind kind) { return g_kit ? g_kit->KindName(static_cast<int>(kind)) : nullptr; }

Vec3 Position(int slot) {
    DkVec3 v{};
    if (g_kit) g_kit->Position(slot, &v);
    return {v.x, v.y, v.z};
}

void SetPosition(int slot, Vec3 position) {
    const DkVec3 v{position.x, position.y, position.z};
    if (g_kit) g_kit->SetPosition(slot, &v);
}

Vec3 Velocity(int slot) {
    DkVec3 v{};
    if (g_kit) g_kit->Velocity(slot, &v);
    return {v.x, v.y, v.z};
}

float Speed() { return g_kit ? g_kit->Speed() : 1.0f; }
void SetSpeed(float multiplier) { if (g_kit) g_kit->SetSpeed(multiplier); }
float Jump() { return g_kit ? g_kit->Jump() : 1.0f; }
void SetJump(float multiplier) { if (g_kit) g_kit->SetJump(multiplier); }

const char* Action(int slot) { return g_kit ? g_kit->Action(slot) : nullptr; }
int ActionCount() { return g_kit ? g_kit->ActionCount() : 0; }
const char* ActionName(int index) { return g_kit ? g_kit->ActionName(index) : nullptr; }

Ability CurrentAbility(int slot) { return static_cast<Ability>(g_kit ? g_kit->Ability(slot) : 0); }
const char* AbilityName(Ability ability) { return g_kit ? g_kit->AbilityName(static_cast<int>(ability)) : nullptr; }
void SetAbility(int slot, Ability ability) { if (g_kit) g_kit->SetAbility(slot, static_cast<int>(ability)); }

int Hp(int slot) { return g_kit ? g_kit->Hp(slot) : -1; }
int HpMax(int slot) { return g_kit ? g_kit->HpMax(slot) : -1; }
void SetHp(int slot, int hp) { if (g_kit) g_kit->SetHp(slot, hp); }
void Damage(int slot, int amount) { if (g_kit) g_kit->Damage(slot, amount); }

uint32_t ButtonsHeld(int slot) { return g_kit ? g_kit->ButtonsHeld(slot) : 0; }
uint32_t ButtonsPressed(int slot) { return g_kit ? g_kit->ButtonsPressed(slot) : 0; }

int MapCount() { return g_kit ? g_kit->MapCount() : 0; }
int MapCurrent() { return g_kit ? g_kit->MapCurrent() : -1; }
const char* MapPath(int map) { return g_kit ? g_kit->MapPath(map) : nullptr; }
const char* MapName(int map) { return g_kit ? g_kit->MapName(map) : nullptr; }
int MapFind(const char* path) { return g_kit ? g_kit->MapFind(path) : -1; }
bool Warp(int map, int entrance) { return g_kit && g_kit->Warp(map, entrance); }
int WarpPending() { return g_kit ? g_kit->WarpPending() : -1; }

void OnSpawn(void (*fn)(int)) { if (g_kit && fn) g_kit->OnSpawn(SpawnTrampoline, AsUser(fn)); }
void OnDespawn(void (*fn)(int)) { if (g_kit && fn) g_kit->OnDespawn(SpawnTrampoline, AsUser(fn)); }

void OnAction(void (*fn)(int, const char*, const char*)) {
    if (g_kit && fn) g_kit->OnAction(ActionTrampoline, AsUser(fn));
}

void OnAbility(void (*fn)(int, Ability, Ability)) {
    if (g_kit && fn) g_kit->OnAbility(AbilityTrampoline, AsUser(fn));
}

void OnHp(void (*fn)(int, int, int)) { if (g_kit && fn) g_kit->OnHp(ValueTrampoline, AsUser(fn)); }
void OnMap(void (*fn)(int, int)) { if (g_kit && fn) g_kit->OnMap(MapTrampoline, AsUser(fn)); }
void OnUpdate(void (*fn)()) { if (g_kit && fn) g_kit->OnUpdate(UpdateTrampoline, AsUser(fn)); }
void OnDamage(int (*fn)(int, int)) { if (g_kit && fn) g_kit->OnDamage(DamageTrampoline, AsUser(fn)); }
void OnFrame(void (*fn)()) { if (g_kit && fn) g_kit->OnFrame(UpdateTrampoline, AsUser(fn)); }
void OnMainMenu(void (*fn)()) { if (g_kit && fn) g_kit->OnMainMenu(UpdateTrampoline, AsUser(fn)); }

bool EnemyExists(int id) { return g_kit && g_kit->EnemyExists(id); }
bool EnemyIsBoss(int id) { return g_kit && g_kit->EnemyIsBoss(id); }
int EnemyKind(int id) { return g_kit ? g_kit->EnemyKind(id) : -1; }
const char* EnemyName(int id) { return g_kit ? g_kit->EnemyName(id) : nullptr; }
const char* EnemyKindName(int kind, bool boss) { return g_kit ? g_kit->EnemyKindName(kind, boss) : nullptr; }
const char* EnemyGameName(int id) { return g_kit ? g_kit->EnemyGameName(id) : nullptr; }
const char* EnemyKindGameName(int kind, bool boss) { return g_kit ? g_kit->EnemyKindGameName(kind, boss) : nullptr; }
int EnemyCount() { return g_kit ? g_kit->EnemyCount() : 0; }

Vec3 EnemyPosition(int id) {
    DkVec3 v{};
    if (g_kit) g_kit->EnemyPosition(id, &v);
    return {v.x, v.y, v.z};
}

void SetEnemyPosition(int id, Vec3 position) {
    const DkVec3 v{position.x, position.y, position.z};
    if (g_kit) g_kit->EnemySetPosition(id, &v);
}

const char* EnemyAction(int id) { return g_kit ? g_kit->EnemyAction(id) : nullptr; }
Ability EnemyAbility(int id) {
    const int ability = g_kit ? g_kit->EnemyAbility(id) : 0;
    return static_cast<Ability>(ability < 0 ? 0 : ability);
}
int EnemyHp(int id) { return g_kit ? g_kit->EnemyHp(id) : -1; }
int EnemyHpMax(int id) { return g_kit ? g_kit->EnemyHpMax(id) : -1; }
void SetEnemyHp(int id, int hp) { if (g_kit) g_kit->EnemySetHp(id, hp); }
void DefeatEnemy(int id) { if (g_kit) g_kit->EnemyDefeat(id); }

void OnEnemySpawn(void (*fn)(int)) { if (g_kit && fn) g_kit->OnEnemySpawn(SpawnTrampoline, AsUser(fn)); }
void OnEnemyDespawn(void (*fn)(int)) { if (g_kit && fn) g_kit->OnEnemyDespawn(SpawnTrampoline, AsUser(fn)); }

void OnEnemyAction(void (*fn)(int, const char*, const char*)) {
    if (g_kit && fn) g_kit->OnEnemyAction(ActionTrampoline, AsUser(fn));
}

void OnEnemyDamage(int (*fn)(int, int)) {
    if (g_kit && fn) g_kit->OnEnemyDamage(DamageTrampoline, AsUser(fn));
}

void OnEnemyDefeat(void (*fn)(int)) { if (g_kit && fn) g_kit->OnEnemyDefeat(SpawnTrampoline, AsUser(fn)); }

bool ItemExists(int id) { return g_kit && g_kit->ItemExists(id); }
bool ItemIsCarry(int id) { return g_kit && g_kit->ItemIsCarry(id); }
int ItemKind(int id) { return g_kit ? g_kit->ItemKind(id) : -1; }
const char* ItemName(int id) { return g_kit ? g_kit->ItemName(id) : nullptr; }
const char* ItemKindName(int kind, bool carry) { return g_kit ? g_kit->ItemKindName(kind, carry) : nullptr; }
int ItemCount() { return g_kit ? g_kit->ItemCount() : 0; }

Vec3 ItemPosition(int id) {
    DkVec3 v{};
    if (g_kit) g_kit->ItemPosition(id, &v);
    return {v.x, v.y, v.z};
}

void SetItemPosition(int id, Vec3 position) {
    const DkVec3 v{position.x, position.y, position.z};
    if (g_kit) g_kit->ItemSetPosition(id, &v);
}

const char* ItemAction(int id) { return g_kit ? g_kit->ItemAction(id) : nullptr; }
int ItemHolder(int id) { return g_kit ? g_kit->ItemHolder(id) : -1; }
void RemoveItem(int id) { if (g_kit) g_kit->ItemRemove(id); }

void OnItemSpawn(void (*fn)(int)) { if (g_kit && fn) g_kit->OnItemSpawn(SpawnTrampoline, AsUser(fn)); }
void OnItemDespawn(void (*fn)(int)) { if (g_kit && fn) g_kit->OnItemDespawn(SpawnTrampoline, AsUser(fn)); }
void OnItemCollect(void (*fn)(int, int)) { if (g_kit && fn) g_kit->OnItemCollect(PairTrampoline, AsUser(fn)); }
void OnItemPickUp(void (*fn)(int, int)) { if (g_kit && fn) g_kit->OnItemPickUp(PairTrampoline, AsUser(fn)); }
void OnItemDrop(void (*fn)(int, int)) { if (g_kit && fn) g_kit->OnItemDrop(PairTrampoline, AsUser(fn)); }

void SetPresence(const Presence& presence) {
    WcPresence p{};
    p.details = presence.details;
    p.state = presence.state;
    p.large_image = presence.largeImage;
    p.large_text = presence.largeText;
    p.party_size = presence.partySize;
    p.party_max = presence.partyMax;
    g_api->presence_set(&p);
}

void ClearPresence() { g_api->presence_set(nullptr); }

void AddMenu(const char* label, void (*draw)()) {
    if (draw) g_api->menu_add(g_info, label, MenuTrampoline, AsUser(draw));
}

namespace Ui {

void Text(const char* format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (g_ui) g_ui->text(line);
}

void TextDim(const char* format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (g_ui) g_ui->text_dim(line);
}

bool Button(const char* label) { return g_ui && g_ui->button(label); }
bool Selectable(const char* label, bool selected) { return g_ui && g_ui->selectable(label, selected); }

bool Checkbox(const char* label, bool& value) {
    int v = value;
    const bool changed = g_ui && g_ui->checkbox(label, &v);
    value = v != 0;
    return changed;
}

bool SliderInt(const char* label, int& value, int min, int max) {
    return g_ui && g_ui->slider_int(label, &value, min, max);
}

bool SliderFloat(const char* label, float& value, float min, float max) {
    return g_ui && g_ui->slider_float(label, &value, min, max);
}

bool InputText(const char* label, char* buffer, uint32_t size) {
    return g_ui && g_ui->input_text(label, buffer, size);
}

void Separator() { if (g_ui) g_ui->separator(); }
void SameLine() { if (g_ui) g_ui->same_line(); }
bool BeginList(const char* id, float width, float height) { return g_ui && g_ui->begin_list(id, width, height); }
void EndList() { if (g_ui) g_ui->end_list(); }
bool BeginMenu(const char* label) { return g_ui && g_ui->begin_menu(label); }
void EndMenu() { if (g_ui) g_ui->end_menu(); }
void PushId(int id) { if (g_ui) g_ui->push_id(id); }
void PopId() { if (g_ui) g_ui->pop_id(); }

} // namespace Ui

} // namespace Dk

extern "C" WC_MOD_EXPORT int wc_mod_init(const WcModApi* api, const WcModInfo* info) {
    if (!api || !info || api->version < WC_MOD_API_VERSION || api->size < sizeof(WcModApi)) return 1;
    g_api = api;
    g_info = info;
    return 0;
}

extern "C" WC_MOD_EXPORT void wc_mod_ready() {
    g_kit = static_cast<const DreamkitApi*>(g_api->import_fn(DREAMKIT_API));
    if (g_kit && g_kit->size < sizeof(DreamkitApi)) g_kit = nullptr;
    if (!g_kit) g_api->log(g_info->id, "dreamkit not loaded, game functions are off");
    ModMain();
}
