// The first code of ours that runs.
//
// The game's loader (rtld) links all modules and hands nn::init::Start a function
// that calls each module's DT_INIT, before the game's own main function. It
// ignores DT_INIT_ARRAY, so the constructors of our globals are run here.
#include "../game/versions.hpp"
#include "game_module.hpp"
#include "log.hpp"

using Constructor = void (*)();
extern "C" __attribute__((visibility("hidden"))) const Constructor g_ConstructorsBegin[], g_ConstructorsEnd[];

void ModMain();                                // main.cpp

extern "C" __attribute__((visibility("hidden"), used)) void ModuleStart() {
    if (!base::FindGame()) {
        if (game::running) base::Log("this build can't do version %s of the game yet - doing nothing", game::running->name);
        else base::Log("unknown version of the game - doing nothing");
        return;
    }
    for (const Constructor* c = g_ConstructorsBegin; c != g_ConstructorsEnd; ++c) (*c)();
    ModMain();
}
