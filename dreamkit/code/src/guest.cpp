#include "guest.h"

namespace DkImpl {

const WcModApi* api = nullptr;

uint32_t Read32(uint32_t at) {
    uint32_t v = 0;
    return api->read32(at, &v) ? v : 0;
}

uint32_t ScopedMember(uint32_t object, uint32_t offset) {
    return object ? Read32(object + offset + 4) : 0;
}

uint32_t Call(WcCpu* cpu, uint32_t fn, std::initializer_list<uint32_t> args) {
    return api->call_guest(cpu, fn, args.begin(), static_cast<int>(args.size()));
}

int ReadVec(uint32_t at, DkVec3* out) {
    return api->readf32(at, &out->x) && api->readf32(at + 4, &out->y) && api->readf32(at + 8, &out->z);
}

void GuestString(uint32_t ptr, char* out, int size) {
    int n = 0;
    uint8_t c = 0;
    while (ptr && n < size - 1 && api->read8(ptr + n, &c) && c) out[n++] = static_cast<char>(c);
    out[n] = 0;
}

bool AddHooks(std::initializer_list<HookSpec> hooks) {
    for (const auto& h : hooks) {
        if (!api->hook_add(h.address, h.kind, h.fn, nullptr, 0)) return false;
    }
    return true;
}

} // namespace DkImpl
