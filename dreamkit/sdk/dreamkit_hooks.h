#pragma once

#include "dreamkit.h"
#include "dreamkit_game.h"

#include <cstdint>
#include <initializer_list>

namespace Dk {

class HookContext {
public:
    uint32_t Arg(int index) const;
    void SetArg(int index, uint32_t value);
    double FloatArg(int index) const;
    void SetFloatArg(int index, double value);
    uint32_t Call(uint32_t function, std::initializer_list<uint32_t> args = {});

    void* cpu;
    const void* call;
};

using HookFn = bool (*)(HookContext& hook);

bool HookBefore(uint32_t address, HookFn fn);
bool HookAfter(uint32_t address, HookFn fn);

uint32_t HeroAddress(int slot);

uint8_t Read8(uint32_t address);
uint16_t Read16(uint32_t address);
uint32_t Read32(uint32_t address);
float ReadFloat(uint32_t address);
void Write8(uint32_t address, uint8_t value);
void Write16(uint32_t address, uint16_t value);
void Write32(uint32_t address, uint32_t value);
void WriteFloat(uint32_t address, float value);

} // namespace Dk
