#pragma once
// Version 1.6.0: places inside functions, for what its compiler made a part of its callers. rando/inlined.hpp uses them.
#include <cstdint>

namespace game::v160 {

// Link's code reads the controller itself: "ldr w9, [controller, #0x10]; tst w9, w8". These are the places behind the
// ldr, matched one by one with 1.9.0's calls of isPlayerActionButtonTrig and -Hold: the register with the
// buttons, the one with those it asks for (or kBit, and then the bit), the action, and pressed (true) or held.
struct Button { uint32_t at; uint8_t reg, mask, bit, action; bool trig; };
inline constexpr uint8_t kBit = 0xff;
inline constexpr Button kButtons[] = {
    {0xb3dfc, 8, kBit, 5, 0x12, false}, {0xb3f24, 9, 8, 0, 0x2, false}, {0xb3f34, 24, kBit, 4, 0x3, false}, {0xe59fb4, 9, kBit, 4, 0x3, true},
    {0xe5a18c, 8, kBit, 4, 0x3, true}, {0xe5b1a4, 9, 8, 0, 0x2, true}, {0xe61f08, 9, kBit, 4, 0x3, true}, {0xe62140, 8, kBit, 4, 0x3, true},
    {0xe66ef4, 8, kBit, 4, 0x3, true}, {0xe68a1c, 8, kBit, 4, 0x3, false}, {0xe69bf4, 8, kBit, 4, 0x3, true}, {0xe6bdc8, 8, kBit, 4, 0x3, true},
    {0xe6e824, 8, kBit, 4, 0x3, false}, {0xe8fdcc, 9, 8, 0, 0x2, false}, {0xe95864, 9, 8, 0, 0x2, true}, {0xea1a78, 9, 8, 0, 0xc, true},
    {0xea1b80, 9, 8, 0, 0x2, true}, {0xeab904, 9, kBit, 0, 0x0, false}, {0xeb906c, 9, kBit, 4, 0x3, true}, {0xebaf60, 8, kBit, 4, 0x3, true},
    {0xebb330, 8, kBit, 4, 0x3, true}, {0xebc34c, 9, 8, 0, 0x2, true}, {0xebe084, 9, 8, 0, 0x2, true}, {0xec5544, 10, kBit, 4, 0x3, false},
    {0xec55dc, 8, kBit, 4, 0x3, false}, {0xec9a74, 9, 8, 0, 0x2, true}, {0xec9ac0, 11, kBit, 4, 0x3, true}, {0xecc8a8, 9, 8, 0, 0x2, true},
    {0xecc8e8, 11, kBit, 4, 0x3, true}, {0xede1bc, 8, kBit, 4, 0x3, true}, {0xedf160, 9, kBit, 4, 0x3, true}, {0xedf618, 9, kBit, 4, 0x3, true},
    {0xedf728, 9, kBit, 4, 0x3, true}, {0xee1f84, 8, kBit, 0, 0x5, true}, {0xee2834, 9, 8, 0, 0x2, false}, {0xee52ac, 8, kBit, 7, 0x11, true},
    {0xee5754, 8, kBit, 7, 0x11, true}, {0xee87f4, 9, 8, 0, 0x2, true}, {0xef0ee0, 8, kBit, 7, 0x11, true}, {0xef227c, 9, 8, 0, 0x2, true},
    {0xef2a2c, 8, kBit, 0, 0x5, true}, {0xef2f70, 9, 8, 0, 0x2, true}, {0xef4254, 9, kBit, 4, 0x3, true}, {0xef4378, 8, kBit, 4, 0x3, true},
    {0xef4648, 9, kBit, 4, 0x3, true}, {0xef4cbc, 9, 8, 0, 0x2, false}, {0xef4d94, 8, kBit, 4, 0x3, true}, {0xef4ff4, 9, kBit, 4, 0x3, true},
    {0xef5a24, 9, 8, 0, 0x2, true}, {0xef69bc, 9, 8, 0, 0x2, false}, {0xefaf34, 9, kBit, 4, 0x3, true}, {0xefbcf8, 9, 8, 0, 0x2, true},
    {0xefbe34, 9, 8, 0, 0x2, true}, {0xeffb1c, 8, kBit, 4, 0x3, true}, {0xeffed8, 8, kBit, 4, 0x3, true}, {0xf00720, 8, kBit, 7, 0x11, true},
    {0xf00c98, 8, kBit, 4, 0x3, true}, {0xf00d54, 8, kBit, 4, 0x3, false}, {0xf00e64, 8, kBit, 4, 0x3, true}, {0xf00fa4, 10, kBit, 4, 0x3, true},
    {0xf011c4, 9, kBit, 4, 0x3, false}, {0xf012d4, 8, kBit, 4, 0x3, false}, {0xf01554, 10, kBit, 4, 0x3, true}, {0xf01c84, 9, kBit, 4, 0x3, false},
    {0xf037f8, 8, kBit, 0, 0x5, true}, {0xf03ed4, 9, 8, 0, 0x2, false}, {0xf040bc, 8, kBit, 4, 0x3, true}, {0xf09818, 9, 8, 0, 0x2, true},
    {0xf0b208, 8, kBit, 4, 0x3, true}, {0xf0b290, 9, kBit, 4, 0x3, false}, {0xf0dc40, 8, kBit, 4, 0x3, true}, {0xf0e188, 8, kBit, 4, 0x3, true},
    {0xf0e1a0, 10, kBit, 4, 0x3, true}, {0xf10614, 9, 8, 0, 0x2, true}, {0xf10628, 8, kBit, 4, 0x3, true}, {0xf107e8, 9, 8, 0, 0x2, true},
    {0xf10a34, 9, kBit, 4, 0x3, true}, {0xf15910, 9, 8, 0, 0x2, true}, {0xf15960, 9, 8, 0, 0x2, false}, {0xf186a8, 8, kBit, 6, 0x1c, true},
    {0xf18810, 8, kBit, 6, 0x1c, false}, {0xf3558c, 8, kBit, 4, 0x3, true}, {0xf3f310, 9, 8, 0, 0xc, false}, {0xf3f558, 9, 8, 0, 0xc, false},
    {0xf3f598, 8, kBit, 5, 0x12, true}, {0xf6c2f4, 8, kBit, 5, 0x12, false}, {0xf6d01c, 8, kBit, 5, 0x12, false}, {0xf6d244, 8, kBit, 5, 0x12, false},
    {0xf6db04, 9, kBit, 5, 0x12, false}, {0xf6db2c, 8, kBit, 5, 0x12, false}, {0xf6e108, 9, 8, 0, 0x2, false}, {0xf75e80, 8, kBit, 4, 0x3, true},
    {0xf766bc, 9, kBit, 5, 0x12, true}, {0xf766c8, 8, kBit, 5, 0x12, false}, {0xf7b638, 8, kBit, 5, 0x12, false}, {0xf833d0, 8, kBit, 4, 0x3, true},
};
inline constexpr unsigned kButtonCount = sizeof(kButtons) / sizeof(kButtons[0]);

inline constexpr uint32_t kFlurryAsked = 0x0f37de4;           // in Link's calc: x19 him; next it reads the byte player.flurryAsked
inline constexpr uint32_t kHeartEvent = 0x0d22348;            // in act_triggerGetItemDemo: bit 0 of w8 is 0 if it has an event, as heart containers have
inline constexpr uint32_t kAmbientName = 0x0b6bf10;           // in AutoPlacementMgr::doSpawn, the request's name is at sp + kAmbientNameAt
inline constexpr uint32_t kAmbientNameAt = 0x3828;
inline constexpr uint32_t kGoodsName[] = {0x1780068, 0x17802b4};      // in countGoodsForSale: x8 the name of x23, an object linked to the seller
inline constexpr uint32_t kCounterPrice = 0x12337c8;          // w0 what the thing of the accessor x20 costs
// Where Link's defence is added up: the level of his head's, body's and legs' armor, in w23 the first time and then in w0.
// The armor itself is what the accessor at sp + 0x58 holds.
inline constexpr uint32_t kArmor[] = {0x0f4f6cc, 0x0f4f76c, 0x0f4f868};
inline constexpr uint32_t kArmorAt = 0x60;
// Which button was pressed on the Game Over screen, in w0 for the action that waits for it and in w8 for the event's query.
inline constexpr uint32_t kGameOverAction = 0x02f9b48, kGameOverQuery = 0x0bac274;
// As an event starts: its flags in x8. Bit 10, it can be skipped, is only missing if it is marked "Forbid" or bit 17 is set.
inline constexpr uint32_t kForbidSkip = 0x1603370;
inline constexpr uint32_t kFoundWindow = 0x1199150, kFoundWindowEnd = 0x1199bc0;      // ScreenMessageGet::onOpenStart

}  // namespace game::v160
