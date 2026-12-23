// Built only with -DSELF_TEST: tries every part of the base in the running game and logs the result.
#if SELF_TEST
#include "base/files.hpp"
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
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

}  // namespace

void SelfTest() {
    base::Log("test: main at %p, formats %d %u %x %08x %5d|%-5d| %c %f %.1f %s %lx", reinterpret_cast<void*>(base::g_Main), -5, 7u, 0xabu, 0xabu, 42, 42, 'c', 1.5, -2.25,
              "text", 0x123456789abcul);
    base::Log("test: readable: main %x, nothing %x", static_cast<unsigned>(base::Readable(base::g_Main, 0x1000)), static_cast<unsigned>(base::Readable(0x1000, 0x1000)));
    base::Log("test: hook %d", g_Frame.Set(game::GameFrameworkNx_procDraw, OnFrame));
}
#endif
