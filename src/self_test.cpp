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
    base::Log("test: missing file %d (0 is right), game font %d, %u bytes, starts '%.4s'", none, font, static_cast<unsigned>(n), reinterpret_cast<const char*>(g_Buffer));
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
    const Vertex tl{x0, y0, 0, 1, u0, v0, r, g, b, a}, bl{x0, y1, 0, 1, u0, v1, r, g, b, a}, br{x1, y1, 0, 1, u1, v1, r, g, b, a}, tr{x1, y0, 0, 1, u1, v0, r, g, b, a};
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
    base::pad::Pretend(mask, static_cast<float>(stick[0]) / 100.0f, static_cast<float>(stick[1]) / 100.0f);
#if SELF_TEST == 2
    static int s_Warp = 0;
    if (stick[2] && stick[2] != s_Warp && Rando::CurrentRun().active) {
        s_Warp = stick[2];
        Rando::Pouch::PlainSafeString key;       // and a full purse
        if (Rando::Pouch::MakeString(key, "CurrentRupee")) base::Call<bool(int, const Rando::Pouch::PlainSafeString*, bool)>(game::setS32ByKey)(9000, &key, false);
        for (int i = 0; i < 3; ++i) Rando::DebugHost::impl::g_WarpTo[i] = static_cast<float>(stick[3 + i]);
        Rando::DebugHost::impl::g_WarpRun = Rando::CurrentRun().id;
        Rando::DebugHost::impl::Store(Rando::DebugHost::impl::g_WarpAsked, 1);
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
    base::Log("test: main at %p, formats %d %u %x %08x %5d|%-5d| %c %f %.1f %s %lx", reinterpret_cast<void*>(base::g_Main), -5, 7u, 0xabu, 0xabu, 42, 42, 'c', 1.5, -2.25,
              "text", 0x123456789abcul);
    base::Log("test: readable: main %x, nothing %x", static_cast<unsigned>(base::Readable(base::g_Main, 0x1000)), static_cast<unsigned>(base::Readable(0x1000, 0x1000)));
    base::Log("test: hook %d", g_Frame.Set(game::GameFrameworkNx_procDraw, OnFrame));
}
#endif
