#pragma once
// Taking over functions of the game.
//
//   inline base::Hook<bool(void* player)> ClimbHook;
//   inline bool OnClimb(void* player) { return Allowed() && ClimbHook.original(player); }
//   ...
//   ClimbHook.Set(game::at->Player_canStartClimb, OnClimb);
//
// Only the first instruction of the function changes: it becomes a branch to ours.
// The one it replaces runs in a stub of our own, followed by a branch back, so
// `original` works, too, and a function may be as short as one instruction.
// Set hooks before the game runs; from then on nothing here changes, so any
// number of threads may go through one.
#include <cstdint>
#include "../game/layout.hpp"

namespace base {

namespace detail {
// original: where to call the function as it was. False (and logged) if it can't be done.
bool Redirect(uint32_t offset, void* to, void*& original);
bool ReplaceSlot(uint32_t offset, void* to);
}  // namespace detail

template <class Signature> class Hook;

template <class R, class... A>
class Hook<R(A...)> {
public:
    using Function = R (*)(A...);
    // Nothing to do where this version has no such function: the feature then has another way.
    bool Set(uint32_t offset, Function ours) {
        if (!game::Has(offset)) return false;
        void* o = nullptr;
        const bool ok = detail::Redirect(offset, reinterpret_cast<void*>(ours), o);
        original = reinterpret_cast<Function>(o);
        return ok;
    }
    Function original = nullptr;               // null until the hook is set
};

// Makes the game call `ours` for a function it imports from the SDK. `slot` is where
// `main` keeps that function's address.
template <class R, class... A>
bool ReplaceImport(uint32_t slot, R (*ours)(A...)) { return detail::ReplaceSlot(slot, reinterpret_cast<void*>(ours)); }

// Stops at one instruction inside a function, for what the compiler has built into others.
//
//   inline void OnCount(base::Registers& r) { r.w(0, 7); }
//   ...
//   base::WatchPlace(game::at->place_goodsCounted, OnCount);
//
// Ours runs before that instruction, sees every register and may change it (sp stays);
// then the instruction runs and the function goes on. It may stand anywhere, but nothing
// may jump over the first half of a pair the handler relies on. One handler can serve many places: r.which.
struct Registers {
    struct Vector { uint64_t low, high; } v[32];
    uint64_t low[16];                          // x0 to x15
    uint64_t high[11];                         // x18 to x28
    uint64_t flags;                            // NZCV
    uint64_t back, which;                      // which: the number the place was given
    uint64_t x16, x17, x29, x30;

    uint64_t& x(unsigned n) { return n < 16 ? low[n] : n == 16 ? x16 : n == 17 ? x17 : n < 29 ? high[n - 18] : n == 29 ? x29 : x30; }
    uint32_t w(unsigned n) { return static_cast<uint32_t>(x(n)); }
    void w(unsigned n, uint32_t to) { x(n) = to; }
    uintptr_t sp() const { return reinterpret_cast<uintptr_t>(this + 1); }
    float s(unsigned n) const { float f; __builtin_memcpy(&f, &v[n], 4); return f; }
    void s(unsigned n, float f) { v[n] = {}; __builtin_memcpy(&v[n], &f, 4); }
};
static_assert(sizeof(Registers) == 784);
bool WatchPlace(uint32_t offset, void (*ours)(Registers&), uint16_t which = 0);

unsigned HookCount();
unsigned HooksFailed();

}  // namespace base
