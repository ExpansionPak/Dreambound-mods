#include "dreamkit.h"
#include "netplay_api.h"

#include <cstring>
#include <string>

using namespace Dk;

namespace {

std::string g_area = "Main menu";
std::string g_sent;
uint32_t g_tick = 0;
NetplayInfoFn g_netplay = nullptr;

std::string AreaFor(const char* name) {
    if (!name || std::strchr(name, '/')) return "Debug room";
    const std::string s = name;
    if (s.compare(0, 9, "World map") == 0) return s;
    return s.substr(0, s.find(", "));
}

NetplayInfo Netplay() {
    NetplayInfo net{};
    net.size = sizeof(net);
    if (!g_netplay) g_netplay = reinterpret_cast<NetplayInfoFn>(Import("netplay.info"));
    if (!g_netplay || !g_netplay(&net)) net.phase = NETPLAY_OFF;
    return net;
}

void Publish() {
    const NetplayInfo net = Netplay();
    std::string details = g_area;
    std::string state;
    uint32_t party = 0;
    if (net.phase == NETPLAY_SESSION) {
        std::string with;
        for (uint32_t i = 0; i < net.players && i < 4; ++i) {
            if (i != net.self && net.names[i][0]) with += (with.empty() ? "" : ", ") + std::string(net.names[i]);
        }
        state = with.empty() ? "Online" : "Online with " + with;
        party = net.players;
    } else if (net.phase == NETPLAY_LOBBY) {
        details = "Online lobby";
        state = std::string("Room ") + net.room;
        party = net.players;
    }
    if (state.size() > 120) state = state.substr(0, 117) + "...";
    const std::string line = details + " | " + (state.empty() ? "(local)" : state) +
                             (party ? " | " + std::to_string(party) + "/4" : "");
    if (line == g_sent) return;
    g_sent = line;
    Log("%s", line.c_str());
    SetPresence({details.c_str(), state.empty() ? nullptr : state.c_str(), "icon", "Dreambound", party,
                 party ? 4u : 0u});
}

void OnMapChanged(int map, int) {
    g_area = AreaFor(MapName(map));
    Publish();
}

void OnMainMenuOpened() {
    g_area = "Main menu";
    Publish();
}

void EveryFrame() {
    if (++g_tick % 30 == 0) Publish();
}

} // namespace

void ModMain() {
    OnMap(OnMapChanged);
    OnMainMenu(OnMainMenuOpened);
    OnFrame(EveryFrame);
    Publish();
}
