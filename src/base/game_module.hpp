#pragma once
// Where the game's `main` is in memory. All addresses in game/versions/ count from there.
#include <cstdint>

namespace base {

inline uintptr_t g_Main = 0;               // set once at the start, never changed

// Finds `main` and its version by the build id (game::running, null if unknown). False if the mod can't run on it.
bool FindGame();

inline uintptr_t At(uint32_t offset) { return g_Main + offset; }

// Call<bool(int)>(offset)(5)
template <class Signature> inline Signature* Call(uint32_t offset) { return reinterpret_cast<Signature*>(g_Main + offset); }

// Variable<T>(offset): something of the game's in `main` itself.
template <class T> inline T& Variable(uint32_t offset) { return *reinterpret_cast<T*>(g_Main + offset); }

}  // namespace base
