#include "base/files.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"

#if SELF_TEST
void SelfTest();
#endif

void ModMain() {
    base::Log("started, game version 1.9.0");
    base::StartFiles();
#if SELF_TEST
    SelfTest();
#endif
    base::Log("%u hooks set, %u failed", base::HookCount(), base::HooksFailed());
}
