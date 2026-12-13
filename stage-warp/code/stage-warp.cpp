#include "dreamkit.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace Dk;

namespace {

char g_filter[64];
bool g_debugRooms = false;
int g_entrance = 0;

bool Contains(const char* text, const char* needle) {
    if (!*needle) return true;
    for (; *text; ++text) {
        int i = 0;
        while (needle[i] && std::tolower(static_cast<unsigned char>(text[i])) ==
                                std::tolower(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (!needle[i]) return true;
    }
    return false;
}

bool IsDebugRoom(const char* path) {
    return !std::strncmp(path, "test/", 5) || !std::strncmp(path, "user/", 5);
}

void DrawMenu() {
    const int now = MapCurrent();
    Ui::Text("Now: %s", now >= 0 ? MapName(now) : "not in a level");
    if (const int pending = WarpPending(); pending >= 0) {
        Ui::TextDim("Warping to %s%s", MapName(pending), now >= 0 ? "" : " when a level loads");
    }
    Ui::Separator();
    Ui::InputText("Search", g_filter, sizeof(g_filter));
    Ui::SliderInt("Entrance", g_entrance, 0, 9);
    Ui::Checkbox("Show debug rooms", g_debugRooms);
    if (Ui::BeginList("maps", 460.0f, 320.0f)) {
        for (int i = 0; i < MapCount(); ++i) {
            const char* path = MapPath(i);
            const char* name = MapName(i);
            if (!path || (!g_debugRooms && IsDebugRoom(path))) continue;
            if (!Contains(name, g_filter) && !Contains(path, g_filter)) continue;
            Ui::PushId(i);
            if (Ui::Selectable(name, i == now) && !Warp(i, g_entrance)) Log("warp refused");
            Ui::PopId();
        }
    }
    Ui::EndList();
    Ui::TextDim("Close F10 to load. Disabled during online play.");
}

int BootWarp() {
    char path[1024];
    char line[96];
    std::snprintf(path, sizeof(path), "%s/warp.txt", ModFolder());
    FILE* f = std::fopen(path, "r");
    if (!f) return -1;
    int map = -1;
    while (map < 0 && std::fgets(line, sizeof(line), f)) {
        line[std::strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        map = std::isdigit(static_cast<unsigned char>(line[0])) ? std::atoi(line) : MapFind(line);
    }
    std::fclose(f);
    return map;
}

} // namespace

void ModMain() {
    AddMenu("Stage Warp", DrawMenu);
    if (const int map = BootWarp(); map >= 0 && Warp(map)) Log("boot warp to %s", MapName(map));
}
