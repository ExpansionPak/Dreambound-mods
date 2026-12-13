#pragma once
#include <array>

namespace DkImpl {

constexpr int kMaxListeners = 16;

struct Listener {
    void* fn;
    void* user;
};

using Listeners = std::array<Listener, kMaxListeners>;

template <typename Fn>
int Listen(Listeners& list, Fn fn, void* user) {
    for (auto& l : list) {
        if (fn && !l.fn) {
            l = {reinterpret_cast<void*>(fn), user};
            return 1;
        }
    }
    return 0;
}

template <typename Fn, typename... Args>
void Emit(const Listeners& list, Args... args) {
    for (const auto& l : list) {
        if (!l.fn) break;
        reinterpret_cast<Fn>(l.fn)(args..., l.user);
    }
}

} // namespace DkImpl
