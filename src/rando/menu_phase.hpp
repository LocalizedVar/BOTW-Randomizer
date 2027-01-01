#pragma once
// A menu over the running game: asked for on the game's thread, shown and closed on the drawing thread.
#include <cstdint>
#include "pos_hud.hpp"
#include "title_menu.hpp"

namespace Rando {

#if CONSOLE_BUILD

inline uint32_t Load(const uint32_t& v) { return __atomic_load_n(&v, __ATOMIC_ACQUIRE); }
inline void Store(uint32_t& v, uint32_t to) { __atomic_store_n(&v, to, __ATOMIC_RELEASE); }

class MenuPhase {
public:
    explicit constexpr MenuPhase(const char* name) : m_Name(name) {}
    bool Closed() const { return Load(m_Phase) == kClosed; }
    // atTitle: on the title screen, where there is no Link.
    void Ask(bool atTitle = false) { m_AtTitle = atTitle; Store(m_Phase, kAsked); }                  // the screen is taken already (TitleMenu::impl::ClaimScreen)

    // The rest is for the drawing thread. Once for each picture: is there something to show? open() gets the menu ready.
    template <class Open> bool Shows(Open open) {
        const uint32_t phase = Load(m_Phase), seq = PosHud::impl::g_TickSeq;
        if (phase == kClosed) {
            HideLastPress();
            return false;
        }
        if (phase == kAsked) {
            TitleMenu::impl::EnsureNames();
            open();
            m_Seq = seq;
            m_Stale = 0;
            Store(m_Phase, kOpen);
        }
        m_Stale = seq == m_Seq ? m_Stale + 1 : 0;
        m_Seq = seq;
        if (m_AtTitle ? !AtTitle() : m_Stale > 60) {                                // Link is gone: loading, or the title screen
            Leave();
            return false;
        }
        base::pad::HideAll(16);
        return true;
    }
    static bool AtTitle() {
        const uint64_t seen = __atomic_load_n(&TitleMenu::impl::g_TitleSeen, __ATOMIC_RELAXED);
        return seen && base::Ticks() < seen + base::kTicksPerSecond / 2;
    }
    void Leave() {
        base::Log("%s: closed, the game moved on", m_Name);
        Close(0);
    }
    void Close(unsigned release = 120) {
        m_Release = release;
        TitleMenu::impl::ReleaseScreen();
        Store(m_Phase, kClosed);
    }

private:
    enum : uint32_t { kClosed, kAsked, kOpen };
    void HideLastPress() {                                 // the press that closed it isn't for the game
        if (!m_Release) return;
        const Ui::Pad p = TitleMenu::impl::ReadPad();
        m_Release = p.a || p.b || p.l || p.r ? m_Release - 1 : 0;
        if (m_Release) base::pad::HideAll(4);
    }

    const char* m_Name;
    uint32_t m_Phase = kClosed, m_Seq = 0;
    bool m_AtTitle = false;
    unsigned m_Stale = 0, m_Release = 0;                   // pictures since Link was last there; pictures left to hide it
};

#endif

}  // namespace Rando
