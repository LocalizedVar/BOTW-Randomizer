#pragma once
// The randomizer's own version numbers. Three separate ones, because they
// answer three different questions:
//
//   kRandomizerVersion  which release made this save (shown to the player, and
//                       stored in every save as "RandomizerVersion").
//   kLogicVersion       does the same seed + settings give the same world? Bump
//                       it whenever the shuffle changes. Part of the race code,
//                       so two players on different logic see different words.
//                       It never affects an existing save: a save carries its
//                       finished item placement, not just the seed.
//   kSaveFormat         layout of the randomizer file in a save (run_state.hpp).
//                       Bump it only for a change old readers can't skip.
#include <cstdint>
#include "text_util.hpp"

namespace Rando {

struct Version { uint8_t major, minor, patch; };
inline constexpr Version kRandomizerVersion{1, 4, 0};
inline constexpr uint32_t kLogicVersion = 16;
inline constexpr uint16_t kSaveFormat = 2;

inline constexpr uint32_t Pack(Version v) {
    return (static_cast<uint32_t>(v.major) << 16) | (static_cast<uint32_t>(v.minor) << 8) | v.patch;
}
inline constexpr Version Unpack(uint32_t v) {
    return {static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v)};
}
inline Str<24> VersionText(Version v) {
    Str<24> s;
    s.Num(v.major).Ch('.').Num(v.minor).Ch('.').Num(v.patch);
    return s;
}

}  // namespace Rando
