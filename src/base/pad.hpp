#pragma once
// The controller: what the player holds, and what the game gets to see of it.
//
// Lengths are counted in the game's own polls (30 a second in this game), so
// something that is hidden stays hidden while the game stands still.
#include <cstdint>

namespace base::pad {

enum class Button : uint8_t { A, B, X, Y, StickL, StickR, L, R, ZL, ZR, Plus, Minus, Left, Up, Right, Down };
constexpr uint64_t Mask(Button b) { return 1ull << static_cast<unsigned>(b); }

void Start();                                  // any number of times

// What the player really does, hidden or not.
bool Held(Button b);
void LeftStick(float& x, float& y);            // -1 to 1; up is positive

// For the game's next n polls. Calling one again starts its count anew.
void HideAll(unsigned polls);
void Hide(uint64_t buttons, unsigned polls);
void Press(uint64_t buttons, unsigned polls);
void StopPressing();

#if SELF_TEST
void Pretend(uint64_t buttons, float x, float y);    // as if the player did this
#endif

}  // namespace base::pad
