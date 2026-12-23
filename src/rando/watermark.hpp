#pragma once
// "Randomizer 0.12.0" in the bottom right corner, always: on the title screen,
// while loading, in the game and over every menu. Draws the notices, too (notice.hpp).
#include <cstdint>
#include "notice.hpp"
#include "text_util.hpp"
#include "ui_draw.hpp"
#include "version.hpp"

namespace WiiXLaunch::BotW::Rando::Watermark {

inline Str<32> Label() {
    Str<32> s;
    return s.Add("Randomizer ").Num(kRandomizerVersion.major).Ch('.').Num(kRandomizerVersion.minor).Ch('.').Num(kRandomizerVersion.patch);
}
// Below the menus' button hints and the game's minimap.
inline void Draw(Ui::Canvas& c) {
    constexpr float kRight = 1270, kTop = 699, kSize = 16;
    const Str<32> s = Label();
    c.Text(c.fonts->body, kRight + 1, kTop + 1, kSize, s.s, {0, 0, 0, 0.7f}, Ui::Align::Right);
    c.Text(c.fonts->body, kRight, kTop, kSize, s.s, {1, 1, 1, 0.75f}, Ui::Align::Right);
}

}  // namespace WiiXLaunch::BotW::Rando::Watermark

#if WIIXL_SWITCH
#include "title_menu.hpp"
#endif

namespace WiiXLaunch::BotW::Rando::Watermark {

#if WIIXL_SWITCH
namespace impl {
inline void OnDraw(NVN::CommandBuffer* cmd, void* dst, int, int) {
    namespace T = TitleMenu::impl;
    if (!T::g_Texture) return;
    T::g_Canvas.Begin(&T::g_Fonts);
    Draw(T::g_Canvas);
    Notice::Draw(T::g_Canvas);
    T::Flush(cmd, dst);
}
}  // namespace impl
inline void Init() { NVN::RegisterDrawCallback(impl::OnDraw); }
#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::Watermark
