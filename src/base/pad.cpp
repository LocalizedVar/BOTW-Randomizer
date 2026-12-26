#include "pad.hpp"
#include "../game/addresses.hpp"
#include "hook.hpp"

// The SDK's functions behind the three replaced imports. States: newest first.
namespace nn::hid {
struct State {                                 // switchbrew.org, "HID services"; the same for all styles
    int64_t number;
    uint64_t buttons;
    int32_t leftX, leftY, rightX, rightY;
    uint32_t attributes, reserved;
};
static_assert(sizeof(State) == 0x28);              // the game keeps 16 of them in 0x280 bytes
struct NpadHandheldState : State {};
struct NpadJoyDualState : State {};
struct NpadFullKeyState : State {};
int GetNpadStates(NpadHandheldState* out, int count, const uint32_t& id);
int GetNpadStates(NpadJoyDualState* out, int count, const uint32_t& id);
int GetNpadStates(NpadFullKeyState* out, int count, const uint32_t& id);
}  // namespace nn::hid

namespace base::pad {
namespace {

using nn::hid::State;

template <class T> T Get(const T& v) { return __atomic_load_n(&v, __ATOMIC_RELAXED); }
template <class T> void Put(T& v, T to) { __atomic_store_n(&v, to, __ATOMIC_RELAXED); }

uint64_t g_Buttons = 0, g_Stick = 0;           // the stick: x and y in one, so both are from the same poll
unsigned g_AllFor = 0;
uint64_t g_HideMask = 0, g_PressMask = 0;
unsigned g_HideFor = 0, g_PressFor = 0;
#if SELF_TEST
uint64_t g_PretendButtons = 0, g_PretendStick = 0;
#endif

bool Count(unsigned& left) {                   // one poll less; true while there were any
    unsigned n = Get(left);
    while (n && !__atomic_compare_exchange_n(&left, &n, n - 1, true, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
    return n != 0;
}
uint64_t Pack(int32_t x, int32_t y) { return static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32 | static_cast<uint32_t>(y); }

void Pass(State* states, int count, uint32_t id) {
    constexpr uint32_t kFirstPlayer = 0, kHandheld = 0x20, kConnected = 1;
    if (count <= 0 || (id != kFirstPlayer && id != kHandheld) || !(states[0].attributes & kConnected)) return;
#if SELF_TEST
    if (const uint64_t b = Get(g_PretendButtons), s = Get(g_PretendStick); b || s) {
        for (int i = 0; i < count; ++i) {
            states[i].buttons |= b;
            if (s) { states[i].leftX = static_cast<int32_t>(s >> 32); states[i].leftY = static_cast<int32_t>(s); }
        }
    }
#endif
    Put(g_Buttons, states[0].buttons);
    Put(g_Stick, Pack(states[0].leftX, states[0].leftY));

    const bool all = Count(g_AllFor);
    const uint64_t hide = Count(g_HideFor) ? Get(g_HideMask) : 0, press = Count(g_PressFor) ? Get(g_PressMask) : 0;
    for (int i = 0; i < count; ++i) {
        State& s = states[i];
        if (all) { s.buttons = 0; s.leftX = s.leftY = s.rightX = s.rightY = 0; }
        s.buttons = (s.buttons & ~hide) | press;
    }
}

template <class T>
int OnGetStates(T* out, int count, const uint32_t& id) {
    const int got = nn::hid::GetNpadStates(out, count, id);
    Pass(out, count, id);
    return got;
}

// The first version's SDK asks for one state at a time.
template <class T>
void OnGetState(T* out, const uint32_t& id) {
    nn::hid::GetNpadStates(out, 1, id);
    Pass(out, 1, id);
}
template <class T>
void Replace(uint32_t slot) {
    if (game::Has(game::in->pad.manyStates)) ReplaceImport(slot, OnGetStates<T>);
    else ReplaceImport(slot, OnGetState<T>);
}

}  // namespace

void Start() {
    static bool s_Done = false;
    if (s_Done) return;
    s_Done = true;
    Replace<nn::hid::NpadHandheldState>(game::at->slot_GetNpadStates_handheld);
    Replace<nn::hid::NpadJoyDualState>(game::at->slot_GetNpadStates_joyDual);
    Replace<nn::hid::NpadFullKeyState>(game::at->slot_GetNpadStates_fullKey);
}

bool Held(Button b) { return Get(g_Buttons) & Mask(b); }
void LeftStick(float& x, float& y) {
    const uint64_t s = Get(g_Stick);
    x = static_cast<float>(static_cast<int32_t>(s >> 32)) / 32767.0f;
    y = static_cast<float>(static_cast<int32_t>(s)) / 32767.0f;
}

void HideAll(unsigned polls) { Put(g_AllFor, polls); }
void Hide(uint64_t buttons, unsigned polls) { Put(g_HideMask, buttons); Put(g_HideFor, polls); }
void Press(uint64_t buttons, unsigned polls) { Put(g_PressMask, buttons); Put(g_PressFor, polls); }
void StopPressing() { Put(g_PressFor, 0u); }

#if SELF_TEST
void Pretend(uint64_t buttons, float x, float y) {
    Put(g_PretendButtons, buttons);
    Put(g_PretendStick, x || y ? Pack(static_cast<int32_t>(x * 32767), static_cast<int32_t>(y * 32767)) : 0);
}
#endif

}  // namespace base::pad
