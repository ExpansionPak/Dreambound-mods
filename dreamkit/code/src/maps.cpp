#include "maps.h"
#include "events.h"
#include "dreamkit_game.h"
#include "guest.h"
#include "netplay_api.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace DkImpl {

namespace {

constexpr int kPathSize = 48;
constexpr int kNameSize = 64;

Listeners g_maps{}, g_update{};
uint32_t g_main = 0;
int g_map = -1;
std::atomic<int> g_warpMap{-1};
std::atomic<int> g_warpEntrance{0};
std::atomic<bool> g_mapsReady{false};
char g_mapPath[Game::MapKind::count][kPathSize];
char g_mapName[Game::MapKind::count][kNameSize];
NetplayInfoFn g_netplay = nullptr;

const char* const kWorlds[] = {
    "Cookie Country", "Raisin Ruins", "Onion Ocean", "White Wafers", "Nutty Noon", "Egg Engines", "Dangerous Dinner",
};

int NumberAfter(const char* s, const char* prefix) {
    const size_t n = std::strlen(prefix);
    return std::strncmp(s, prefix, n) == 0 ? std::atoi(s + n) : 0;
}

void NameMap(int map, const char* group, const char* stage, const char* room) {
    char* out = g_mapName[map];
    const int world = NumberAfter(group, "level");
    const int step = NumberAfter(room, "Step");
    if (world >= 1 && world <= 7) {
        std::snprintf(out, kNameSize, "%s %d-%d, room %d", kWorlds[world - 1], world, NumberAfter(stage, "stage"),
                      step);
    } else if (!std::strcmp(group, "challenge")) {
        std::snprintf(out, kNameSize, "Challenge %d, room %d", NumberAfter(stage, "stage"), step);
    } else if (!std::strcmp(stage, "lvmap")) {
        const int w = NumberAfter(room, "Level");
        std::snprintf(out, kNameSize, "World map, %s", w >= 1 && w <= 7 ? kWorlds[w - 1] : room);
    } else if (!std::strcmp(stage, "ship")) {
        std::snprintf(out, kNameSize, "Lor Starcutter, %s", room);
    } else if (!std::strcmp(stage, "arena")) {
        std::snprintf(out, kNameSize, "The Arena, %s", room);
    } else if (!std::strcmp(stage, "arenaex")) {
        std::snprintf(out, kNameSize, "The True Arena, %s", room);
    } else {
        std::snprintf(out, kNameSize, "%s/%s/%s", group, stage, room);
    }
}

void LoadMaps() {
    if (g_mapsReady.load()) return;
    char group[16], stage[16], room[16];
    for (int i = 0; i < Game::MapKind::count; ++i) {
        const uint32_t e = Game::MapKind::table + static_cast<uint32_t>(i) * Game::MapKind::entry;
        GuestString(Read32(e + 8), group, sizeof(group));
        GuestString(Read32(e + 12), stage, sizeof(stage));
        GuestString(Read32(e + 16), room, sizeof(room));
        std::snprintf(g_mapPath[i], kPathSize, "%s/%s/%s", group, stage, room);
        NameMap(i, group, stage, room);
    }
    g_mapsReady.store(true);
}

bool InNetplaySession() {
    if (!g_netplay) g_netplay = reinterpret_cast<NetplayInfoFn>(api->import_fn("netplay.info"));
    NetplayInfo info{};
    info.size = sizeof(info);
    return g_netplay && g_netplay(&info) && info.phase == NETPLAY_SESSION;
}

void ApplyWarp(WcCpu* cpu) {
    const int map = g_warpMap.load();
    if (map < 0) return;
    const uint32_t changer = Call(cpu, Game::Component::sceneChanger, {g_main});
    uint8_t ending = 1;
    if (!changer || !api->read8(changer + Game::SceneChanger::isSceneEnd, &ending) || ending) return;
    g_warpMap.store(-1);
    Call(cpu, Game::SceneChanger::changeDoor,
         {changer, static_cast<uint32_t>(map), static_cast<uint32_t>(g_warpEntrance.load())});
}

int OnMainCtor(WcCpu*, const WcHookCall* call, void*) {
    const int was = g_map;
    LoadMaps();
    g_main = call->args[0];
    g_map = static_cast<int>(Read32(call->args[1] + Game::Context::mapKind));
    if (g_warpMap.load() == g_map) g_warpMap.store(-1);
    Emit<DkMapFn>(g_maps, g_map, was);
    return 1;
}

int OnMainDtor(WcCpu*, const WcHookCall* call, void*) {
    if (call->args[0] == g_main) g_main = 0;
    return 1;
}

int OnMainUpdate(WcCpu* cpu, const WcHookCall* call, void*) {
    if (call->args[0] != g_main) return 1;
    Emit<DkUpdateFn>(g_update);
    ApplyWarp(cpu);
    return 1;
}

int OnStepRecipeCreate(WcCpu*, const WcHookCall* call, void*) {
    if (const int map = g_warpMap.load(); map >= 0) {
        api->write32(call->args[1] + Game::Context::mapKind, static_cast<uint32_t>(map));
    }
    return 1;
}

} // namespace

bool AddMapHooks() {
    return AddHooks({
        {Game::Main::ctor, WC_HOOK_PRE, OnMainCtor},
        {Game::Main::dtor, WC_HOOK_PRE, OnMainDtor},
        {Game::Main::updateMain, WC_HOOK_PRE, OnMainUpdate},
        {Game::SequenceStep::RecipeCreate, WC_HOOK_PRE, OnStepRecipeCreate},
    });
}

int MapCount() { return Game::MapKind::count; }
int MapCurrent() { return g_main ? g_map : -1; }

const char* MapPath(int map) {
    LoadMaps();
    return map >= 0 && map < Game::MapKind::count ? g_mapPath[map] : nullptr;
}

const char* MapName(int map) {
    LoadMaps();
    return map >= 0 && map < Game::MapKind::count ? g_mapName[map] : nullptr;
}

int MapFind(const char* path) {
    LoadMaps();
    for (int i = 0; path && i < Game::MapKind::count; ++i) {
        if (!std::strcmp(g_mapPath[i], path)) return i;
    }
    return -1;
}

int Warp(int map, int entrance) {
    if (map < 0 || map >= Game::MapKind::count || entrance < 0 || InNetplaySession()) return 0;
    g_warpEntrance.store(entrance);
    g_warpMap.store(map);
    return 1;
}

int WarpPending() { return g_warpMap.load(); }
int OnMap(DkMapFn fn, void* user) { return Listen(g_maps, fn, user); }
int OnUpdate(DkUpdateFn fn, void* user) { return Listen(g_update, fn, user); }

} // namespace DkImpl
