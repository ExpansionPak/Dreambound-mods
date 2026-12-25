#pragma once

#include <cstdint>
#include <string>
#include <vector>

// one mod of the host's list, "id@version#hash" + 'c' when it has code
// digits of the checksum in a room, all 64 for trusted ones after download
constexpr size_t kHashLen = 32;

struct ModRef {
    std::string id;
    std::string version;
    std::string hash; // first kHashLen hex digits of the digest
    bool code = false;
};

std::vector<ModRef> ParseMods(const std::string& text);
// everything a yes was for: name, files, code or not
std::string ModKey(const ModRef& mod);
std::string ModText(const std::vector<ModRef>& mods);

void ModsInit(const std::string& root);
// what this pc runs, load order, longest list that fits a hello
std::vector<ModRef> RunningMods(bool untrusted);
// our own helper mods that are on here, session or not
std::vector<std::string> HelperMods();
bool HaveMod(const ModRef& mod);
// matches a checksum of the release list
// installed and on
bool RunsMod(const ModRef& mod);
bool TrustedMod(const ModRef& mod);
// all files of a mod in one piece, empty = can't be sent
std::vector<uint8_t> PackMod(const ModRef& mod);
// checks paths and digest, false = nothing left on disk
bool UnpackMod(const std::vector<uint8_t>& blob, const ModRef& mod, const std::string& folder);
// files in folder/id are still the ones from the list
bool CheckMod(const ModRef& mod, const std::string& folder);
