// What a run from before logic 14 has in the world must not change: prints a sum over what enemies hold
// and what lies around, for runs with the settings such a run has. tests/run.py knows the right answer,
// which is what version 1.1.0 printed (compiled with its own headers).
#include <cstdio>
#include <initializer_list>
#include "rando/run_state.hpp"
#include "rando/loose_items.hpp"
using namespace Rando;
int main() {
    uint32_t h = 2166136261u;
    for (int mode = 1; mode < 3; ++mode)
        for (uint64_t seed = 0; seed < 12; ++seed) {
            Values v = VanillaValues();
            v[Id::LooseItems] = mode;
            v[Id::WildItems] = mode == 2 ? Val::WildAnything : Val::WildSameKind;
            v[Id::EnemyWeapons] = 1;
            v[Id::EnemyDrops] = 1;
            v[Id::Dlc] = 1;
            v[Id::EnemySpawns] = mode == 1 ? Val::EnemiesShuffledExtreme : Val::EnemiesRandomWild;
            for (const auto& s : Loose::kSpots) h = Fnv32(Loose::ThingName(Loose::Now(v, seed, s)), h);
            for (const auto& s : Loose::kPatches) h = Fnv32(Loose::ThingName(Loose::Now(v, seed, s)), h);
            for (const auto& s : Enemies::kSpawns)
                if (Enemies::Exists(v, s))
                    for (unsigned slot = 0; slot < 6; ++slot)
                        for (const char* was : {"", "Weapon_Sword_004", "Weapon_Bow_001", "NormalArrow"}) {
                            const char* now = Enemies::Equipment(v, seed, s.hash, slot, was);
                            h = Fnv32(now ? now : "-", h);
                        }
        }
    printf("%08x\n", h);
}
