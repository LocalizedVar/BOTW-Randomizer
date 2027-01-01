#pragma once
// Where things are inside the game's objects, as far as only the randomizer needs them; the rest is in the SDK's game/layout.hpp.
//
//   const float x = *reinterpret_cast<const float*>(player + game::in::actor::matrix + 0x0c);
//
// Four values: 1.9.0, 1.8.2 and 1.8.1, 1.6.0, 1.0.0. A fifth one is the Wii U's, 1.5.0; without it that one isn't known yet.
// "vtable" is a place in the object's table of virtual functions, for base::Virtual(). The Wii U's: where the table is << 16 | the place in it.
//
// Taken to be the same in every version, and so written where they are used. Check them for each new one:
//   - a SafeString is { vtable, text }, a BufferedSafeString has its size behind that
//   - the game's file formats: event flows (events.hpp, talk.hpp, welcome_host.hpp, sword.hpp), text, archives
//   - numbers that stand for something: Link's actions and commands and the pot's message (abilities.hpp), kinds of
//     items in the inventory, states of a dialog, the star among the stamps (hint_host.hpp), the answers of the
//     Game Over screen (challenges.hpp) and of the Master Mode window (title_menu.hpp)
#include "game/number.hpp"

namespace game::in {

namespace string {  // sead::SafeString
inline constexpr Number assign{0x10, 0x10, 0x10, 0x10, 0x40014};       // vtable: operator=
}

namespace instances {  // what slot_* in Addresses are
inline constexpr Number direct{kAbsent, kAbsent, 1, kAbsent, 1};          // 1: the pointer or the vtable itself is there, not its address
}

namespace ai {  // an AI or action of an actor
inline constexpr Number actor{0x8, 0x8, 0x8, 0x8, 0x0};                // its actor
}

namespace actor {  // ksys::act::Actor
inline constexpr Number name{0x8, 0x8, 0x8, 0x8, 0x4};                 // its name, a FixedSafeString<64>
inline constexpr Number matrix{0x398, 0x398, 0x398, 0x398, 0x1f8};     // where it is: 3 rows of 4 numbers, the last of each its place
inline constexpr Number rootAi{0x558, 0x558, 0x558, 0x558, 0x390};
inline constexpr Number motions{0x560, 0x560, 0x560, 0x560, 0x394};    // ActorSystem ASList: what his body does
inline constexpr Number params{0x570, 0x570, 0x570, 0x570, 0x39c};     // ActorParam
inline constexpr Number mapId{0x640, 0x640, 0x640, 0x640, 0x408};      // HashId of its map object
inline constexpr Number mapData{0x648, 0x648, 0x648, 0x648, 0x40c};    // a MubinIter on that object
}

namespace params {  // ksys::act::ActorParam, and what is in the parameter objects of a weapon
inline constexpr Number list{0xa8, 0xa8, 0xa8, 0xa8, 0x78};            // to the general parameters
inline constexpr Number count{0x2b0, 0x2b0, 0x2b0, 0x2b0, 0x240};      // how many objects
inline constexpr Number objects{0x2b8, 0x2b8, 0x2b8, 0x2b8, 0x244};    // the list of them
inline constexpr Number general{0x1, 0x1, 0x1, 0x1, 0x1};              // number of the object
inline constexpr Number generalLife{0x70, 0x70, 0x70, 0x70, 0x3c};     // place in it
inline constexpr Number attack{0x8, 0x8, 0x8, 0x8, 0x8};
inline constexpr Number attackPower{0x50, 0x50, 0x50, 0x50, 0x2c};
inline constexpr Number guard{0x9, 0x9, 0x9, 0x9, 0x9};
inline constexpr Number guardPower{0x90, 0x90, 0x90, 0x90, 0x4c};
inline constexpr Number armorEffect{0x19, 0x19, 0x19, 0x19, 0x19};
inline constexpr Number armorEffectType{0x58, 0x58, 0x58, 0x58, 0x2c}; // a text
inline constexpr Number masterSword{0x13, 0x13, 0x13, 0x13, 0x13};
inline constexpr Number masterSwordPower{0x70, 0x70, 0x70, 0x70, 0x3c}; // while it glows
}

namespace actorLink {  // a link to an actor (BaseProcLink)
inline constexpr Number actor{0x8, 0x8, 0x8, 0x8, 0x4};
}

namespace mapObject {  // ksys::map::Object, PreActor
inline constexpr Number data{0x28, 0x28, 0x28, 0x28, 0x1c};            // a MubinIter
}

namespace player {  // uking::act::Player
inline constexpr Number setMatrix{0x2a8, 0x2a8, 0x2a8, 0x2a8, 0xe802ac}; // vtable: setMtx
inline constexpr Number inWater{0x68f, 0x68f, 0x68f, 0x68f, 0x437};    // a byte
inline constexpr Number waterSurface{0x6f0, 0x6f0, 0x6f0, 0x6f0, 0x474}; // its height
inline constexpr Number guard{0xc40, 0xc40, 0xc40, 0xb30, 0x83c};      // bit 3: he guards; bit 25: he crouches
inline constexpr Number ground{0xcfc, 0xcfc, 0xcfc, 0xbec, 0x8ec};     // bit 3: he stands in a bog
inline constexpr Number flurryAsked{0x1278, 0x1278, 0x1278, 0x1168, 0xdc8}; // a byte: an enemy attacks
inline constexpr Number controller{0x17d0, 0x17d0, 0x17d0, 0x16c0, 0x1298};
inline constexpr Number body{0x1870, 0x1870, 0x1870, 0x1760, 0x1328};
inline constexpr Number command{0x1cb0, 0x1cb0, 0x1cb0, 0x1b98, 0x16dc}; // what A would do
inline constexpr Number noCommand{0x54, 0x54, 0x54, 0x52, 0x54};       // its number for nothing
inline constexpr Number stick{0x209c, 0x209c, 0x209c, 0x1f70, 0x1ac4}; // how far it is pushed
inline constexpr Number rideInfo{0x26b0, 0x26b0, 0x26b0, 0x2580, 0x1f74}; // HorseRideInfo
}

namespace motions {  // what his body does
inline constexpr Number nameOf{kAbsent, kAbsent, kAbsent, kAbsent, 0x370e458}; // address: the function for it. The others' code for that is in abilities.hpp
}

namespace body {  // what Link touches
inline constexpr Number wall{0xc8, 0xc8, 0xc8, 0xc8, 0x74};
inline constexpr Number wallFlags{0x1f0, 0x1f0, 0x1f0, 0x1f0, 0x1b8};  // of the wall; bit 4: it can be climbed
}

namespace whistle {  // uking::act::PlayerNormal
inline constexpr Number left{0x50, 0x50, 0x50, 0x50, 0x38};            // time until he whistles
}

namespace playerInfo {  // uking::act::PlayerInfo
inline constexpr Number maxLife{0xa0, 0xa0, 0xa0, 0xa0, 0x64};         // in quarters of a heart
inline constexpr Number maxStamina{0xa8, 0xa8, 0xa8, 0xa8, 0x6c};      // 1000 for each wheel
}

namespace message {  // ksys::Message
inline constexpr Number type{0x20, 0x20, 0x20, 0x20, 0x24};            // vtable: getType
}

namespace drops {  // uking::act::DropData
inline constexpr Number flags{0xc, 0xc, 0xc, 0xc, 0x8};
inline constexpr Number tables{0xe, 0xe, 0xe, 0xe, 0xa};               // which there are
inline constexpr Number first{0x10, 0x10, 0x10, 0x10, 0xc};            // the first table
inline constexpr Number entry{0x18, 0x18, 0x18, 0x18, 0xc};            // size of an entry
inline constexpr Number entryItem{0x10, 0x10, 0x10, 0x10, 0x4};        // the text of its name
}

namespace changeScene {  // uking::action::ChangeScene and ChangeSceneBase
inline constexpr Number startType{0x20, 0x20, 0x20, 0x20, 0x10};       // pointer to it
inline constexpr Number event{0x28, 0x28, 0x28, 0x28, 0x14};
inline constexpr Number entry{0x38, 0x38, 0x38, 0x38, 0x1c};
inline constexpr Number startTypeNow{0x48, 0x48, 0x48, 0x48, 0x24};    // the number itself
inline constexpr Number map{0x58, 0x58, 0x58, 0x58, 0x2c};
inline constexpr Number position{0x68, 0x68, 0x68, 0x68, 0x34};
}

namespace eventMgr {  // ksys::evt::Manager
inline constexpr Number running{0x1d128, 0x1d128, 0x1d128, 0x1d128, 0x174b4}; // a byte
inline constexpr Number state{kAbsent, kAbsent, 0x1d2f4, kAbsent};     // bit 8: the last one didn't start. Only with startEvent
}

namespace eventPlayer {  // uking::event::EventPlayer
inline constexpr Number event{0x8, 0x8, 0x8, 0x8, 0x0};
inline constexpr Number skipState{0x10, 0x10, 0x10, 0x10, 0x8};
}

namespace event {  // ksys::evt::Event
inline constexpr Number name{0x18, 0x18, 0x18, 0x18, 0x8};             // the text or a pointer to it
inline constexpr Number flags{0x340, 0x340, 0x340, 0x340, 0x278};      // bit 37: it is being skipped
}

namespace gdt {  // ksys::gdt::Manager
inline constexpr Number sets{0xbd8, 0xbd8, 0xbd8, 0xbd8, 0x6fc};       // two pointers to TriggerParams
inline constexpr Number full{kAbsent, kAbsent, 0xbe8, kAbsent};        // bytes: how to ask, both sets, locked. Only without setBoolByKey
}

namespace flagSet {  // ksys::gdt::TriggerParam
inline constexpr Number numbers{0x18, 0x18, 0x18, 0x18, 0x10};         // S32: count, then the list
inline constexpr Number places{0x108, 0x108, 0x108, 0x108, 0xc4};      // lists of Vec3f: count, then the list
inline constexpr Number getHash{0x10, 0x10, 0x10, 0x10, 0x14};         // vtable of a flag
inline constexpr Number getPlace{0x98, 0x98, 0x98, 0x98, 0x9c};        // vtable of a flag of a list
inline constexpr Number least{0x10, 0x10, 0x10, 0x10};                 // in a full flag; the greatest follows
inline constexpr Number hash{0x1c, 0x1c, 0x1c, 0x1c};                  // in a full flag
}

namespace screenMgr {  // eui::ScreenMgr
inline constexpr Number count{0x28, 0x28, 0x28, 0x28, 0x14};
inline constexpr Number screens{0x30, 0x30, 0x30, 0x30, 0x18};               // the list
inline constexpr Number dungeonMessage{0x26, 0x26, 0x26, 0x24, 0x26};  // number of ScreenDungeonTitleOrMessage
inline constexpr Number masterMode{0x31, 0x31, 0x31, kAbsent, 0x31};         // number of ScreenHardMode
inline constexpr Number window{0x39, 0x39, 0x39, 0x36, 0x3a};                // number of ScreenSystemWindow00
}

namespace screen {  // eui::Screen
inline constexpr Number close{0x30, 0x30, 0x30, 0x30, 0xc0034};                 // vtable
inline constexpr Number sound{0xf0, 0xf0, 0xf0, 0xf0, 0x8c};           // link to where its sounds are played
inline constexpr Number state{0xfe, 0xfe, 0xfe, 0xfe, 0x96};                 // 0 closed, 1 opening, 2 open, 3 closing
}

namespace button {  // eui::ButtonBase
inline constexpr Number setGrey{0x120, 0x120, 0x120, 0x120, 0x100124}; // vtable
}

namespace dungeonMessage {  // the screen that says what a monk says
inline constexpr Number state{0x314, 0x2fc, 0x2fc, 0x2fc, 0x1c0};      // 3: silent
}

namespace masterMode {  // uking::ui::ScreenHardMode
inline constexpr Number result{0x371c, 0x3704, 0x3704, kAbsent, 0x1c24};
inline constexpr Number mayClose{0x3739, 0x3721, 0x3721, kAbsent, 0x1c39};
}

namespace title {  // uking::ui::ScreenTitle
inline constexpr Number done{0x3650, 0x3638, 0x3638, 0x3620, 0x1b7c};
inline constexpr Number slot{0x3658, 0x3640, 0x3640, 0x3628, 0x1b84};
inline constexpr Number step{kAbsent, kAbsent, 0x363c, 0x3624};        // -1: nothing chosen. Only without newGameCancelled
inline constexpr Number stepToo{kAbsent, kAbsent, 0x3680, 0x3650};
}

namespace window {  // uking::ui::ScreenSystemWindow00
inline constexpr Number firstOfTwo{0x36b0, 0x3698, 0x3698, 0x3698, 0x1bac}; // a button
inline constexpr Number firstOfThree{0x36b8, 0x36a0, 0x36a0, 0x36a0, 0x1bb0}; // a button
inline constexpr Number layout{kAbsent, kAbsent, 0x36c4, kAbsent};     // which one it shows, 0x5c: two buttons. Only without an InfoData_hasTag
}

namespace pauseMenu {  // uking::ui::ScreenPauseMenu
inline constexpr Number selected{0x3648, 0x3630, 0x3630, 0x3630, 0x1b80}; // the PouchItem
}

namespace pouchItem {  // uking::ui::PouchItem
inline constexpr Number type{0x18, 0x18, 0x18, 0x18, 0x8};
inline constexpr Number name{0x28, 0x28, 0x28, 0x28, 0x18};            // a SafeString
inline constexpr Number worn{0x24, 0x24, 0x24, kAbsent, 0x14};         // a byte. Only with putOnDefaultArmor
}

namespace dialog {  // uking::ui::ScreenMessageDialog
inline constexpr Number choices{0x318, 0x300, 0x300, 0x300, 0x1c0};
inline constexpr Number choiceCount{0x61, 0x61, 0x61, 0x61, 0x41};     // in what that leads to
inline constexpr Number state{0x368, 0x350, 0x350, 0x350, 0x1e8};      // 1 typing, 2 waiting
}

namespace letters {  // eui::LetterAnimControl
inline constexpr Number typing{0x5e, 0x5e, 0x5e, 0x5e, 0x3e};
inline constexpr Number speed{0x60, 0x60, 0x60, 0x60, 0x40};
}

namespace textSearcher {  // eui::TextSearcher
inline constexpr Number messages{0x8, 0x8, 0x8, 0x8, 0x4};             // the MessageSet it looks in
}

namespace textBox {  // nn::ui2d::TextBox
inline constexpr Number name{0xb8, 0xb8, 0xb8, 0xb8, 0x80};
}

namespace soundMgr {  // ksys::snd::UiSoundMgr
inline constexpr Number player{0x40, 0x40, 0x40, 0x40, 0x20};
}

namespace mapMenu {  // uking::ui::MapAppDataMgr
inline constexpr Number ready{0x28, 0x28, 0x28, 0x28, 0x14};
inline constexpr Number stampCount{0x610, 0x610, 0x610, 0x4c8, 0x468};
inline constexpr Number stamps{0x618, 0x618, 0x618, 0x4d0, 0x470};     // the list
inline constexpr Number freeStamp{0x650, 0x650, 0x650, 0x508, 0x48c};  // the next one
inline constexpr Number stampFlags{0x3c, 0x3c, 0x3c, 0x3c, 0x2c};      // in a stamp; bit 4: in use
}

namespace shopList {  // uking::act::NpcShopData
inline constexpr Number count{0x8, 0x8, 0x8, 0x8, 0x0};
inline constexpr Number entries{0x10, 0x10, 0x10, 0x10, 0x4};          // the list
inline constexpr Number entry{0x48, 0x48, 0x48, 0x48, 0x3c};           // size of an entry; it begins with the name
inline constexpr Number entryPrice{0x38, 0x38, 0x38, 0x38, 0x2c};
}

namespace saves {  // uking::SaveSystem
inline constexpr Number slots{0x40, 0x40, 0x40, 0x40, 0x30};
inline constexpr Number slotSize{0x308, 0x308, 0x308, 0x310, 0x2f0};
inline constexpr Number next{kAbsent, kAbsent, kAbsent, 0x30};         // what it does next. Only without a resetSaveSystemForNewGame of the title's
}

namespace dlc {  // ksys::aoc::Manager
inline constexpr Number version{0xd8, 0xd8, 0xd0, kAbsent, 0x78};      // 0x300 is 3.0
}

namespace symbols {  // Layout/Common.sblarc in Pack/Bootup.pack, unpacked (rando/icons.hpp)
inline constexpr Number orb{0x13bee00, 0x13bce00, 0x1370a00, 0xb4bc00}; // Nt_FadeIconKokufuku_00^d
inline constexpr Number beasts{0x1746600, 0x1744600, 0x16f8200, 0xe91400}; // Nt_IconSinJuNewMapL_00^s - 03
}

}  // namespace game::in
