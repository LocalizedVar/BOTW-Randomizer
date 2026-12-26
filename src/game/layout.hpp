#pragma once
// Where things are inside the game's own objects, for the version that is running:
//
//   const float x = *reinterpret_cast<const float*>(player + game::in->actor.matrix + 0x0c);
//
// These places move between versions as well as the addresses do, so each version has its own
// numbers in versions/. "vtable" is a place in the object's table of virtual functions.
//
// Taken to be the same in every version, and so written where they are used. Check them for each new one:
//   - a SafeString is { vtable, text }, a BufferedSafeString has its size behind that
//   - the game's file formats: event flows (events.hpp, talk.hpp, welcome_host.hpp, sword.hpp), text, archives
//   - numbers that stand for something: Link's actions and commands and the pot's message (abilities.hpp), kinds of
//     items in the inventory, states of a dialog, the star among the stamps (hint_host.hpp), the answers of the
//     Game Over screen (challenges.hpp) and of the Master Mode window (title_menu.hpp)
#include <cstdint>

namespace game {

// "This version of the game has no such thing", in Addresses and in Layout: its compiler made the function a part of
// its callers, or the thing came later. Whoever uses a number that can be this asks Has() first.
inline constexpr uint32_t kAbsent = 0xffffffff;
inline constexpr bool Has(uint32_t number) { return number != kAbsent; }

struct Layout {
    struct {                                                   // sead::SafeString
        uint32_t assign;                                   // vtable: operator=
    } string;
    struct {                                                   // what slot_* in Addresses are
        uint32_t direct;                                   // 1: the pointer or the vtable itself is there, not its address
    } instances;
    struct {                                                   // an AI or action of an actor
        uint32_t actor;                                    // its actor
    } ai;
    struct {                                                   // ksys::act::Actor
        uint32_t name;                                     // its name, a FixedSafeString<64>
        uint32_t matrix;                                   // where it is: 3 rows of 4 numbers, the last of each its place
        uint32_t rootAi;
        uint32_t motions;                                  // ActorSystem ASList: what his body does
        uint32_t params;                                   // ActorParam
        uint32_t mapId;                                    // HashId of its map object
        uint32_t mapData;                                  // a MubinIter on that object
    } actor;
    struct {                                                   // ksys::act::ActorParam, and what is in the parameter objects of a weapon
        uint32_t list;                                     // to the general parameters
        uint32_t count;                                    // how many objects
        uint32_t objects;                                  // the list of them
        uint32_t general;                                  // number of the object
        uint32_t generalLife;                              // place in it
        uint32_t attack;
        uint32_t attackPower;
        uint32_t guard;
        uint32_t guardPower;
        uint32_t masterSword;
        uint32_t masterSwordPower;                         // while it glows
    } params;
    struct {                                                   // ksys::map::Object, PreActor
        uint32_t data;                                     // a MubinIter
    } mapObject;
    struct {                                                   // uking::act::Player
        uint32_t setMatrix;                                // vtable: setMtx
        uint32_t inWater;                                  // a byte
        uint32_t waterSurface;                             // its height
        uint32_t guard;                                    // bit 3: he guards; bit 25: he crouches
        uint32_t ground;                                   // bit 3: he stands in a bog
        uint32_t flurryAsked;                              // a byte: an enemy attacks
        uint32_t controller;
        uint32_t body;
        uint32_t command;                                  // what A would do
        uint32_t noCommand;                                // its number for nothing
        uint32_t stick;                                    // how far it is pushed
        uint32_t rideInfo;                                 // HorseRideInfo
    } player;
    struct {                                                   // what Link touches
        uint32_t wall;
        uint32_t wallFlags;                                // of the wall; bit 4: it can be climbed
    } body;
    struct {                                                   // uking::act::PlayerNormal
        uint32_t left;                                     // time until he whistles
    } whistle;
    struct {                                                   // uking::act::PlayerInfo
        uint32_t maxLife;                                  // in quarters of a heart
        uint32_t maxStamina;                               // 1000 for each wheel
    } playerInfo;
    struct {                                                   // ksys::Message
        uint32_t type;                                     // vtable: getType
    } message;
    struct {                                                   // uking::act::DropData
        uint32_t flags;
        uint32_t tables;                                   // which there are
        uint32_t first;                                    // the first table
        uint32_t entry;                                    // size of an entry
        uint32_t entryItem;                                // the text of its name
    } drops;
    struct {                                                   // uking::action::ChangeScene and ChangeSceneBase
        uint32_t startType;                                // pointer to it
        uint32_t event;
        uint32_t entry;
        uint32_t startTypeNow;                             // the number itself
        uint32_t map;
        uint32_t position;
    } changeScene;
    struct {                                                   // ksys::evt::Manager
        uint32_t running;                                  // a byte
        uint32_t state;                                    // bit 8: the last one didn't start. Only with startEvent
    } eventMgr;
    struct {                                                   // uking::event::EventPlayer
        uint32_t event;
        uint32_t skipState;
    } eventPlayer;
    struct {                                                   // ksys::evt::Event
        uint32_t name;                                     // the text or a pointer to it
        uint32_t flags;                                    // bit 37: it is being skipped
    } event;
    struct {                                                   // ksys::gdt::Manager
        uint32_t sets;                                     // two pointers to TriggerParams
        uint32_t full;                                     // bytes: how to ask, both sets, locked. Only with TriggerParam_getBool
    } gdt;
    struct {                                                   // ksys::gdt::TriggerParam
        uint32_t numbers;                                  // S32: count, then the list
        uint32_t places;                                   // lists of Vec3f: count, then the list
        uint32_t getHash;                                  // vtable of a flag
        uint32_t getPlace;                                 // vtable of a flag of a list
        uint32_t least;                                    // in a full flag; the greatest follows
        uint32_t hash;                                     // in a full flag
    } flagSet;
    struct {                                                   // eui::ScreenMgr
        uint32_t count;
        uint32_t screens;                                  // the list
        uint32_t dungeonMessage;                           // number of ScreenDungeonTitleOrMessage
        uint32_t masterMode;                               // number of ScreenHardMode
        uint32_t window;                                   // number of ScreenSystemWindow00
    } screenMgr;
    struct {                                                   // eui::Screen
        uint32_t close;                                    // vtable
        uint32_t sound;                                    // link to where its sounds are played
        uint32_t state;                                    // 0 closed, 1 opening, 2 open, 3 closing
    } screen;
    struct {                                                   // eui::ButtonBase
        uint32_t setGrey;                                  // vtable
    } button;
    struct {                                                   // the screen that says what a monk says
        uint32_t state;                                    // 3: silent
    } dungeonMessage;
    struct {                                                   // uking::ui::ScreenHardMode
        uint32_t result;
        uint32_t mayClose;
    } masterMode;
    struct {                                                   // uking::ui::ScreenTitle
        uint32_t done;
        uint32_t slot;
        uint32_t step;                                     // -1: nothing chosen. Only without newGameCancelled
        uint32_t stepToo;
    } title;
    struct {                                                   // uking::ui::ScreenSystemWindow00
        uint32_t firstOfTwo;                               // a button
        uint32_t firstOfThree;                             // a button
        uint32_t layout;                                   // which one it shows, 0x5c: two buttons. Only without an InfoData_hasTag
    } window;
    struct {                                                   // uking::ui::ScreenPauseMenu
        uint32_t selected;                                 // the PouchItem
    } pauseMenu;
    struct {                                                   // uking::ui::PouchItem
        uint32_t type;
        uint32_t name;                                     // a SafeString
        uint32_t worn;                                     // a byte. Only with putOnDefaultArmor
    } pouchItem;
    struct {                                                   // uking::ui::ScreenMessageDialog
        uint32_t choices;
        uint32_t choiceCount;                              // in what that leads to
        uint32_t state;                                    // 1 typing, 2 waiting
    } dialog;
    struct {                                                   // eui::LetterAnimControl
        uint32_t typing;
        uint32_t speed;
    } letters;
    struct {                                                   // eui::TextSearcher
        uint32_t messages;                                 // the MessageSet it looks in
    } textSearcher;
    struct {                                                   // nn::ui2d::TextBox
        uint32_t name;
    } textBox;
    struct {                                                   // ksys::snd::UiSoundMgr
        uint32_t player;
    } soundMgr;
    struct {                                                   // uking::ui::MapAppDataMgr
        uint32_t ready;
        uint32_t stampCount;
        uint32_t stamps;                                   // the list
        uint32_t freeStamp;                                // the next one
        uint32_t stampFlags;                               // in a stamp; bit 4: in use
    } mapMenu;
    struct {                                                   // uking::act::NpcShopData
        uint32_t count;
        uint32_t entries;                                  // the list
        uint32_t entry;                                    // size of an entry; it begins with the name
        uint32_t entryPrice;
    } shopList;
    struct {                                                   // uking::SaveSystem
        uint32_t slots;
        uint32_t slotSize;
        uint32_t next;                                     // what it does next. Only without a resetSaveSystemForNewGame of the title's
    } saves;
    struct {                                                   // the SDK's functions for the controller
        uint32_t manyStates;                               // 1: GetNpadStates(states, count, id), kAbsent: GetNpadState(state, id)
    } pad;
    struct {                                                   // ksys::aoc::Manager
        uint32_t version;                                  // 0x300 is 3.0
    } dlc;
    struct {                                                   // sead::GameFrameworkNx, sead::GraphicsNvn
        uint32_t commands;                                 // in the framework: the CommandBuffer
        uint32_t device;
        uint32_t display;
        uint32_t texturePool;
        uint32_t samplerPool;
    } graphics;
    struct {                                                   // sead::DisplayBufferNvn
        uint32_t size;                                     // width and height
        uint32_t index;                                    // of the next texture
        uint32_t textures;
        uint32_t count;                                    // a byte
    } display;
    struct {                                                   // Layout/Common.sblarc in Pack/Bootup.pack, unpacked (rando/icons.hpp)
        uint32_t orb;                                      // Nt_FadeIconKokufuku_00^d
        uint32_t beasts;                                   // Nt_IconSinJuNewMapL_00^s - 03
    } symbols;
};

// The running version's. Set together with game::at.
inline const Layout* in = nullptr;

}  // namespace game
