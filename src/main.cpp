#include "base/files.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "game/version.hpp"
#include "rando/rando.hpp"

#if SELF_TEST
void SelfTest();
#endif

// Before the game's own main function; see base/start.cpp.
void ModMain() {
    base::Log("started, game version %s", game::g_Running->name);
    base::StartFiles();
    base::pad::Start();
    base::screen::Start();
#if SELF_TEST != 1                             // 1 tries only the base
    Rando::Init();
#endif
#if SELF_TEST
    SelfTest();
#endif
    base::Log("%u hooks set, %u failed", base::HookCount(), base::HooksFailed());
}
