#pragma once
// Taking over functions of the game.
//
//   inline base::Hook<bool(void* player)> ClimbHook;
//   inline bool OnClimb(void* player) { return Allowed() && ClimbHook.original(player); }
//   ...
//   ClimbHook.Set(game::Player_canStartClimb, OnClimb);
//
// Only the first instruction of the function changes: it becomes a branch to ours.
// The one it replaces runs in a stub of our own, followed by a branch back, so
// `original` works, too, and a function may be as short as one instruction.
// Set hooks before the game runs; from then on nothing here changes, so any
// number of threads may go through one.
#include <cstdint>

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
    bool Set(uint32_t offset, Function ours) {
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

unsigned HookCount();
unsigned HooksFailed();

}  // namespace base
