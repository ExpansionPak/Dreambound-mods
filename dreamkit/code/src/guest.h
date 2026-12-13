#pragma once
#include "dreamkit_abi.h"
#include "wc_mod_api.h"

#include "dreamkit_game.h"

#include <initializer_list>

namespace DkImpl {

namespace Game = Dk::Game;

extern const WcModApi* api;

uint32_t Read32(uint32_t at);
uint32_t ScopedMember(uint32_t object, uint32_t offset);
uint32_t Call(WcCpu* cpu, uint32_t fn, std::initializer_list<uint32_t> args);
int ReadVec(uint32_t at, DkVec3* out);
void GuestString(uint32_t ptr, char* out, int size);

struct HookSpec {
    uint32_t address;
    int kind;
    WcHookFn fn;
};

bool AddHooks(std::initializer_list<HookSpec> hooks);

} // namespace DkImpl
