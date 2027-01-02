// Built only with -DSELF_TEST=1: tries every part of the base in the running game and logs the result.
// With -DSELF_TEST=2 it only listens to the remote control, for testing the randomizer itself.
#if SELF_TEST
#include "base/files.hpp"
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#if SELF_TEST == 2
#include "rando/rando.hpp"
#endif
#include "base/system.hpp"
#include "game/addresses.hpp"

namespace {

base::Hook<void(void*)> g_Frame;
unsigned g_Frames = 0;
uint64_t g_Since = 0;
uint8_t g_Buffer[1 << 20];

void TryFiles() {
    const char* const path = "sd:/BOTW Randomizer/self test.txt";
    const char text[] = "written by the self test";
    char back[64] = {};
    size_t n = 0;
    base::MakeFolder("sd:/BOTW Randomizer");
    const bool wrote = base::WriteWhole(path, text, sizeof(text) - 1), read = base::ReadWhole(path, back, sizeof(back), n);
    base::Log("test: file written %d, read %d, %u bytes: '%s'", wrote, read, static_cast<unsigned>(n), back);
    const bool shorter = base::WriteWhole(path, "short", 5) && base::ReadWhole(path, back, sizeof(back), n);
    base::Log("test: made shorter %d, %u bytes", shorter, static_cast<unsigned>(n));
    const bool none = base::ReadWhole("sd:/BOTW Randomizer/no such file", back, sizeof(back), n);
    const bool font = base::ReadWhole("content:/Font/Font_US.sbfarc", g_Buffer, sizeof(g_Buffer), n);
    base::Log("test: missing file %d (0 is right), game font %d, %u bytes, starts '%.4s'", none, font, static_cast<unsigned>(n),
              reinterpret_cast<const char*>(g_Buffer));
}

void OnFrame(void* framework) {
    if (!g_Frames) g_Since = base::Ticks();
    g_Frame.original(framework);
    if (++g_Frames == 10 && base::FilesReady()) TryFiles();
    if (g_Frames % 120 == 0 && g_Frames <= 480)
        base::Log("test: frame %u after %u ms", g_Frames, static_cast<unsigned>((base::Ticks() - g_Since) * 1000 / base::kTicksPerSecond));
}

// ---- drawing and the pad --------------------------------------------------

using base::screen::Vertex;

void Rectangle(float x, float y, float w, float h, float u0, float v0, float u1, float v1, float r, float g, float b, float a) {
    const float x0 = x * 2 - 1, x1 = (x + w) * 2 - 1, y0 = 1 - y * 2, y1 = 1 - (y + h) * 2;
    const Vertex tl{x0, y0, 0, 1, u0, v0, r, g, b, a}, bl{x0, y1, 0, 1, u0, v1, r, g, b, a}, br{x1, y1, 0, 1, u1, v1, r, g, b, a},
        tr{x1, y0, 0, 1, u1, v0, r, g, b, a};
    const Vertex v[6] = {tl, bl, br, tl, br, tr};
    base::screen::Draw(v, 6);
}

// Left half: white. Right half: fields of 64 pixels, red growing to the right, green downwards.
void OnReady() {
    uint8_t* p = base::screen::Scratch();
    for (unsigned y = 0; y < base::screen::kTextureHeight; ++y)
        for (unsigned x = 0; x < base::screen::kTextureWidth; ++x, p += 4) {
            const bool field = x >= 512, dark = field && ((x ^ y) & 64);
            p[0] = field ? static_cast<uint8_t>((x - 512) / 2) : 255; p[1] = field ? static_cast<uint8_t>(y / 2) : 255;
            p[2] = field ? 0 : 255; p[3] = dark ? 96 : 255;
        }
    base::Log("test: texture %d", base::screen::SetTexture(base::screen::Scratch()));
}

#if SELF_TEST == 2
// "sd:/time.txt": the hour it stays, for what only comes at night.
// The game's clock counts to 360 in a day.
base::Hook<void(void* timeMgr)> g_Clock;
int g_Hour = -1;
void OnClock(void* timeMgr) {
    if (const uintptr_t info = g_Hour >= 0 ? Rando::Challenges::impl::PlayerInfo() : 0; info && Rando::Challenges::impl::Life(info) > 0)
        Rando::Challenges::impl::SetLife(info, 12);    // and he can't die
    if (g_Hour >= 0 && game::Has(game::TimeMgr_setTime)) base::Call<void(void*, float)>(game::TimeMgr_setTime)(timeMgr, static_cast<float>(g_Hour * 15));
    g_Clock.original(timeMgr);
}
void ReadHour() {
    static bool s_Read = false;
    if (s_Read) return;
    s_Read = true;
    char text[4] = {};
    size_t n = 0;
    if (!base::ReadWhole("sd:/time.txt", text, sizeof(text) - 1, n) || !n) return;
    int hour = 0;
    for (const char* c = text; *c >= '0' && *c <= '9'; ++c) hour = hour * 10 + (*c - '0');
    g_Hour = hour;
    base::Log("test: always %d o'clock", hour);
}
// "sd:/locks.txt": which abilities are locked, as a hexadecimal mask, whatever the run says.
void ReadLocks() {
    static unsigned s_Turn = 0;
    if (s_Turn++ % 32) return;
    char text[12] = {};
    size_t n = 0;
    uint32_t mask = 0;
    if (!base::ReadWhole("sd:/locks.txt", text, sizeof(text) - 1, n) || !n) mask = ~0u;
    else for (const char* c = text; *c > ' '; ++c) mask = mask << 4 | static_cast<uint32_t>(*c <= '9' ? *c - '0' : (*c | 0x20) - 'a' + 10);
    __atomic_store_n(&Rando::Abilities::impl::g_Forced, mask, __ATOMIC_RELAXED);
}
// "sd:/snap.txt": 1 to 4 keep what Link is like now, 1 and 3 in one state, 2 and 4 in another.
// Then the places are logged that tell the two states apart.
void ReadSnap() {
    static unsigned s_Turn = 0;
    static char s_Last = 0;
    if (s_Turn++ % 32) return;
    constexpr unsigned kWords = 0x2800 / 4;
    static uint32_t s_Kept[4][kWords];
    char text[4] = {};
    size_t n = 0;
    const uintptr_t p = Rando::PosHud::impl::g_Player;
    if (!base::ReadWhole("sd:/snap.txt", text, sizeof(text) - 1, n) || !n || text[0] == s_Last || text[0] < '1' || text[0] > '4' || !p) return;
    s_Last = text[0];
    __builtin_memcpy(s_Kept[s_Last - '1'], reinterpret_cast<const void*>(p), sizeof(s_Kept[0]));
    base::Log("test: snap %c", s_Last);
    if (s_Last != '4') return;
    for (unsigned i = 0; i < kWords; ++i) {
        const uint32_t a = s_Kept[0][i], b = s_Kept[1][i];
        if (a != b && a == s_Kept[2][i] && b == s_Kept[3][i]) base::Log("test: +%x %08x %08x", i * 4, a, b);
    }
}
#endif

// "sd:/autopilot.txt": the buttons as a hexadecimal mask, then the left stick, -100 to 100.
void ReadAutopilot() {
    char text[64] = {};
    size_t n = 0;
    if (!base::ReadWhole("sd:/autopilot.txt", text, sizeof(text) - 1, n) || !n) return;
    const char* c = text;
    uint64_t mask = 0;
    for (;; ++c) {
        if (*c >= '0' && *c <= '9') mask = mask * 16 + static_cast<unsigned>(*c - '0');
        else if (*c >= 'a' && *c <= 'f') mask = mask * 16 + static_cast<unsigned>(*c - 'a' + 10);
        else break;
    }
    int stick[6] = {};                         // then, for a warp: its number (from 1) and the place
    for (int& v : stick) {
        while (*c == ' ') ++c;
        const bool minus = *c == '-';
        if (minus) ++c;
        while (*c >= '0' && *c <= '9') v = v * 10 + (*c++ - '0');
        if (minus) v = -v;
    }
    base::pad::Pretend(mask, {.leftX = static_cast<float>(stick[0]) / 100.0f, .leftY = static_cast<float>(stick[1]) / 100.0f});
#if SELF_TEST == 2
    // "sd:/enemies.txt": one digit, the choice of Enemy Spawns, under the newest rules whatever the save says.
    ReadHour();
    ReadLocks();
    ReadSnap();
    static bool s_Asked = false;
    if (!s_Asked && Rando::CurrentRun().active) {
        s_Asked = true;
        char mode[4] = {};
        size_t m = 0;
        if (base::ReadWhole("sd:/enemies.txt", mode, sizeof(mode) - 1, m) && m) {
            Rando::Run& run = const_cast<Rando::Run&>(Rando::CurrentRun());
            run.values[Rando::Id::EnemySpawns] = mode[0] - '0';
            run.values[Rando::Id::AllEnemies] = 2;
            run.values[Rando::Id::EnemyWeapons] = run.values[Rando::Id::EnemyDrops] = run.values[Rando::Id::Dlc] = 1;
            Rando::Enemies::Prepare(run.values, run.seed);
            base::Log("test: enemies %d, seed %llx", mode[0] - '0', static_cast<unsigned long long>(run.seed));
        }
    }
    // "sd:/effects.txt" is there: food and armor effects are shuffled whatever the save says, and Link gets some of both to try.
    static bool s_Effects = false;
    if (!s_Effects && Rando::CurrentRun().active && Rando::PosHud::impl::g_Player) {
        s_Effects = true;
        char some[4] = {};
        size_t m = 0;
        if (base::ReadWhole("sd:/effects.txt", some, sizeof(some) - 1, m) && m) {
            Rando::Run& run = const_cast<Rando::Run&>(Rando::CurrentRun());
            run.values[Rando::Id::FoodEffects] = run.values[Rando::Id::ArmorEffects] = 1;
            Rando::Effects::Prepare(run.values, run.seed);
            const Rando::Effects::Table now = Rando::Effects::Build(run.values, run.seed);
            namespace D = Rando::DebugHost::impl;
            D::g_Order.names = 0;
            for (const char* name : {"PlayerStole2", "Armor_014_Head", "Armor_014_Upper", "Armor_014_Lower", "Item_Fruit_H", "Item_Mushroom_J", "Item_Fruit_D"}) {
                D::g_Order.name[D::g_Order.names++] = name;
                int effect = -1;
                for (unsigned i = 0; i < Rando::Effects::kFoodCount; ++i)
                    if (Rando::Eq(Rando::Effects::kFoods[i].name, name)) effect = Rando::Effects::kFoods[now.food[i]].effect;
                if (const int i = Rando::Effects::PieceOf(name); i >= 0) effect = Rando::Effects::kPieces[now.piece[i]].effect;
                if (effect >= 0) base::Log("test: %s gives %s", name, Rando::Effects::kNames[effect]);
            }
            D::g_Order.times = 5;
            D::g_OrderRun = run.id;
            Rando::Store(D::g_OrderAsked, 1);
        }
    }
    // "sd:/give.txt": a sign, then items Link gets, by name, one each. Another sign: again
    static char s_Sign = 0;
    static unsigned s_Look = 0;
    if (Rando::CurrentRun().active && Rando::PosHud::impl::g_Player && s_Look++ % 16 == 0) {
        static char read[512] = {}, some[512] = {};
        size_t m = 0;
        namespace D = Rando::DebugHost::impl;
        if (base::ReadWhole("sd:/give.txt", read, sizeof(read) - 1, m) && m > 2 && read[0] != s_Sign) {
            s_Sign = read[0];
            read[m] = 0;
            __builtin_memcpy(some, read + 2, sizeof(some) - 2);
            D::g_Order.names = 0;
            for (char* at = some; *at && D::g_Order.names < sizeof(D::g_Order.name) / sizeof(D::g_Order.name[0]);) {
                D::g_Order.name[D::g_Order.names++] = at;
                while (*at > ' ') ++at;
                while (*at && *at <= ' ') *at++ = 0;
            }
            D::g_Order.times = 1;
            D::g_OrderRun = Rando::CurrentRun().id;
            Rando::Store(D::g_OrderAsked, 1);
        }
    }
    // "sd:/flags.txt": a sign, then the names of the game's flags to set, or to clear with a '-' in front. Another sign: again
    static char s_FlagSign = 0;
    static unsigned s_FlagLook = 0;
    if (char text[256] = {}; Rando::CurrentRun().active && s_FlagLook++ % 16 == 0) {
        size_t m = 0;
        if (base::ReadWhole("sd:/flags.txt", text, sizeof(text) - 1, m) && m > 2 && text[0] != s_FlagSign) {
            s_FlagSign = text[0];
            for (char* at = text + 2; *at > ' ';) {
                char* name = at;
                while (*at > ' ') ++at;
                while (*at && *at <= ' ') *at++ = 0;
                const bool on = *name != '-';
                Rando::GameCalls::SetBool(name + !on, on);
                base::Log("test: flag %s is now %d", name + !on, on);
            }
        }
    }
    static unsigned s_Turn = 0;
    if (char over[4] = {}; !Rando::Tracker::impl::g_Over && s_Turn++ % 32 == 0) {
        size_t m = 0;
        Rando::Tracker::impl::g_Over = base::ReadWhole("sd:/over.txt", over, sizeof(over) - 1, m) && m;
    }
    static int s_Warp = 0;
    if (stick[2] && stick[2] != s_Warp && Rando::CurrentRun().active) {
        s_Warp = stick[2];
        Rando::GameCalls::SetS32("CurrentRupee", 9000);        // and a full purse
        Rando::GameCalls::SetBool("FirstTouchdown", true);     // or no skeletons come
        if (stick[3] == 9999) {                 // into shrine number stick[4]
            const auto& t = Rando::Entrances::impl::Inside(static_cast<unsigned>(stick[4]));
            base::Log("test: into %s %s", t.map.s, t.pos.s);
            base::Call<void(const char*, const char*, void*)>(game::startWarpDemo)(t.map.s, t.pos.s, nullptr);
            return;
        }
        for (int i = 0; i < 3; ++i) Rando::DebugHost::impl::g_WarpTo[i] = static_cast<float>(stick[3 + i]);
        Rando::DebugHost::impl::g_WarpRun = Rando::CurrentRun().id;
        Rando::Store(Rando::DebugHost::impl::g_WarpAsked, 1);
    }
#endif
}

void OnPicture(base::screen::Size size) {
    static unsigned s_Pictures = 0;
    if (++s_Pictures == 1) base::Log("test: first picture, %d x %d", size.width, size.height);
    if (s_Pictures % 2 == 0) ReadAutopilot();
#if SELF_TEST == 1
    Rectangle(0.02f, 0.03f, 0.10f, 0.10f, 0.1f, 0.1f, 0.2f, 0.2f, 1, 0.9f, 0.2f, 1);
    Rectangle(0.13f, 0.03f, 0.20f, 0.30f, 0.5f, 0, 1, 1, 1, 1, 1, 1);
    for (unsigned i = 0; i < 16; ++i) {
        const bool held = base::pad::Held(static_cast<base::pad::Button>(i));
        Rectangle(0.02f + 0.03f * static_cast<float>(i), 0.90f, 0.025f, 0.04f, 0.1f, 0.1f, 0.2f, 0.2f, held ? 0 : 1, held ? 1 : 0, 0, held ? 1 : 0.4f);
    }
    if (base::pad::Held(base::pad::Button::L)) base::pad::HideAll(4);         // L held: the game sees nothing
    if (base::pad::Held(base::pad::Button::R)) base::pad::Press(base::pad::Mask(base::pad::Button::Down), 4);
#endif
}

}  // namespace

void SelfTest() {
    base::pad::Start();
    base::screen::Start();
#if SELF_TEST == 1
    base::screen::OnReady(OnReady);
#endif
    base::screen::OnFrame(OnPicture);
    base::Log("test: main at %p, formats %d %u %x %08x %5d|%-5d| %c %f %.1f %s %lx", reinterpret_cast<void*>(base::g_Main), -5, 7u, 0xabu, 0xabu, 42, 42, 'c',
              1.5, -2.25, "text", 0x123456789abcul);
    base::Log("test: readable: main %x, nothing %x", static_cast<unsigned>(base::Readable(base::g_Main, 0x1000)),
              static_cast<unsigned>(base::Readable(0x1000, 0x1000)));
#if SELF_TEST == 2
    g_Clock.Set(game::TimeMgr_calc, OnClock);
#endif
    base::Log("test: hook %d", g_Frame.Set(game::GameFrameworkNx_procDraw, OnFrame));
}
#endif
