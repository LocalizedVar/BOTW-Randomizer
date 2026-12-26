// A new version: its numbers in versions/, a line in kVersions, a Complete() below.
// Until it has been ported, a line with nullptr is enough for the log to call it by its name.
#include "versions.hpp"
#include <array>
#include <bit>
#include "versions/v100.hpp"
#include "versions/v160.hpp"
#include "versions/v182.hpp"
#include "versions/v190.hpp"

namespace game {
namespace {

// The place of the first number that is missing, -1: none. All of them are uint32_t.
template <class T> constexpr int FirstMissing(const T& table) {
    const auto all = std::bit_cast<std::array<uint32_t, sizeof(T) / sizeof(uint32_t)>>(table);
    for (unsigned i = 0; i < all.size(); ++i) if (!all[i]) return static_cast<int>(i);
    return -1;
}
// A hook on nothing, or a read from the wrong place, would take the game down: nothing may be missing.
template <const Addresses& kAddresses, const Layout& kLayout> constexpr bool Complete() {
    static_assert(FirstMissing(kAddresses) == -1, "an address is missing (the number is its place in Addresses, from 0)");
    static_assert(FirstMissing(kLayout) == -1, "a place is missing (the number is its place in Layout, from 0)");
    return true;
}
static_assert(Complete<v190::kAddresses, v190::kLayout>());
static_assert(Complete<v100::kAddresses, v100::kLayout>());
static_assert(Complete<v160::kAddresses, v160::kLayout>());
static_assert(Complete<v182::kAddresses, v182::kLayout>());

}  // namespace

const Version kVersions[] = {
    {"1.9.0", 0x1b79320, {0xCD, 0x57, 0xB2, 0x3F, 0xA4, 0xBB, 0xAD, 0x65, 0x80, 0x3D, 0x97, 0x88, 0xC0, 0x18, 0x21, 0xEE}, &v190::kAddresses, &v190::kLayout, Content::k180},
    {"1.8.2", 0x1a1efb0, {0xDE, 0x0B, 0x6A, 0xC4, 0xEF, 0xC1, 0xDD, 0xA7, 0xF8, 0x0F, 0x6D, 0x75, 0x98, 0xEC, 0x7A, 0x7D}, &v182::kAddresses, &v182::kLayout, Content::k180},
    {"1.8.1", 0x1a1efb0, {0xA1, 0x2F, 0x75, 0xF4, 0x9B, 0x36, 0xF4, 0xB8, 0xD5, 0x63, 0x4A, 0xFE, 0x41, 0x30, 0xD5, 0x24}, &v182::kAddresses, &v182::kLayout, Content::k180},
    {"1.6.0", 0x2a6cdb8, {0x8E, 0x99, 0x78, 0xD5, 0x0B, 0xDD, 0x20, 0xB4, 0xC8, 0x39, 0x5A, 0x10, 0x6C, 0x27, 0xFF, 0xDE}, &v160::kAddresses, &v160::kLayout, Content::k160},
    {"1.0.0", 0x20670b4, {0x20, 0x94, 0xF1, 0x52, 0x83, 0x66, 0x83, 0xA3, 0x63, 0x2C, 0x61, 0x53, 0xFD, 0x84, 0xAB, 0x80}, &v100::kAddresses, &v100::kLayout, Content::k100},
    // Not ported yet
    {"1.5.0", 0x2352e74, {0x16, 0xA9, 0x19, 0x92, 0xBB, 0xA7, 0x12, 0x01, 0xE9, 0x87, 0x56, 0xF3, 0xBC, 0x8F, 0x5D, 0x2F}, nullptr, nullptr, Content::k160},
};
const unsigned kVersionCount = sizeof(kVersions) / sizeof(kVersions[0]);

}  // namespace game
