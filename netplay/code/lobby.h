#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class LobbyPhase { Idle, Hosting, Browsing, Searching, InRoom };
enum class LobbyNote { None, HostLeft, Lost, JoinFailed, OtherVersion, CodeMods, Unreachable };

struct LobbyRoom {
    uint32_t code = 0;
    uint32_t players = 0;
    uint32_t cap = 0;
    std::string name;
};

// question for this player, no is the default
struct LobbyAsk {
    bool danger = false;
    std::string title;
    std::vector<std::string> lines;
    std::string no;
    std::string yes;
    uint32_t serial = 0;
};

const LobbyAsk* LobbyQuestion();
void LobbyAnswer(bool yes);
bool LobbyAskAgain();
// download of the host's mods, -1 = none running
int LobbyModPercent();
void LobbyInit(const char* root, const char* version);
// anyone or friends only, then hosts
void LobbyAskHost();
bool LobbyAsksHost();
void LobbyDropAsk();
// hidden = not in the room list, code only
bool LobbyHost(bool hidden);
bool LobbyPrivate();
// list rooms until one is picked
bool LobbyBrowse();
const std::vector<LobbyRoom>& LobbyRooms();
// matchmaker answered since LobbyBrowse
bool LobbyListed();
void LobbyRefresh();
void LobbyJoinCode(uint32_t code);
std::string LobbyCodeText(uint32_t code);
uint32_t LobbyCodeFrom(const std::string& text);
void LobbyLeave();
// window close
void LobbyOnExit();
bool LobbyStart();
void LobbyPoll();
LobbyNote LobbyTakeNote();
LobbyPhase LobbyCurrentPhase();
uint32_t LobbyPlayers();
// players we can reach, with save
uint32_t LobbyReady();
bool LobbyIsHost();
// present players in session order, player 1 first
std::vector<std::string> LobbyNames();
// same order, ms, -1 for you or unknown
std::vector<int> LobbyPings();
std::string LobbyCode();
bool LobbyCanStart();
// started and we have what we need
bool LobbyShouldRestart();
// does not return on success
void LobbyRestart();
// relaunch with own save, showLater: error window at the main menu
void LobbyErrorRelaunch(bool showLater);
void SpawnSelf();
// once, after a LobbyErrorRelaunch boot
bool LobbyTakeBootError();
