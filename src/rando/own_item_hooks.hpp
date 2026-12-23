#pragma once
// Makes the randomizer's own items (own_items.hpp) real. The game has none of them, so
// they are made up at run time:
//
//   data   InfoData::getActorIter is the one way from an actor's name to its row
//          of ActorInfo. Our names get the row of the Korok Seed, so to the
//          inventory they are key items that stack and can't be sold or dropped.
//   files  An object of that name, should the game want to make one, loads the
//          Korok Seed's files (allocParam, requestLoadActorPack).
//   text   MessageSet::findMessage is where every text is looked up by its label;
//          "<item>_Name" and "_Desc" are answered from here, and what people say
//          while Link can't talk (talk.hpp), and the notices (notice.hpp).
//   scene  An ability or a soul is found the way the Paraglider is, with its own tune and
//          light: the game does that for items with the tag kSpecialTag. It asks for it by
//          name (query::CheckGetDemoType..., InfoData::hasTag) and, in the window that shows
//          the item, in the item's row (ScreenMessageGet::onOpenStart, 0xa24364 / 0xe2a30c).
//   icon   The two functions that make an icon's path get another item's name instead.
//
// The inventory and the save know them by their own names, so they never mix with
// Korok Seeds. On always: such an item in the inventory must work in any save.
//
// A save that holds one needs the mod. Without it the name means nothing.
#include <cstdint>
#include "placement.hpp"
#if WIIXL_SWITCH
#include <wiixlaunch.hpp>
#include "chests.hpp"
#include "notice.hpp"
#include "skip.hpp"
#include "talk.hpp"
#endif

namespace WiiXLaunch::BotW::Rando::OwnItems {

// The actor whose data and files stand in for `name`; any other name stays as it is.
inline const char* Data(const char* name) { return FindOwn(name) >= 0 ? kItemNames[kSeedItem] : name; }

#if WIIXL_SWITCH

namespace impl {

using Chests::impl::MakeString;
using Chests::impl::PlainSafeString;
using Chests::impl::Plausible;

inline int Ours(const PlainSafeString* s) { return s ? FindOwn(s->top) : -1; }

inline constexpr uint32_t kSpecialTag = 0x7025851a;
inline bool Special(const char* name) { const int own = FindOwn(name); return own >= 0 && (IsAbility(own) || IsSoul(own)); }

WIIXL_HOOK_DEFINE_TRAMPOLINE(ActorRowHook) {
    static bool Callback(uintptr_t info, void* row, const char* name, bool log) {
        // The window that shows what was found: there it has the Paraglider's row.
        const bool shown = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) == WiiXLaunch::ResolveTargetRaw(0xe2a3d4);
        return Orig(info, row, shown && Special(name) ? kItemNames[kParagliderItem] : Data(name), log);
    }
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(TagHook) {
    static bool Callback(uintptr_t info, const char* name, uint32_t tag) { return (tag == kSpecialTag && Special(name)) || Orig(info, name, tag); }
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(AllocParamHook) {
    static uintptr_t Callback(uintptr_t mgr, const char* name, bool* created) { return Orig(mgr, Data(name), created); }
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(ActorPackHook) {
    static bool Callback(uintptr_t mgr, void* path, void* request, const PlainSafeString* name, uint32_t x) {
        PlainSafeString model;
        if (Ours(name) >= 0 && MakeString(model, kItemNames[kSeedItem])) {
            WIIXL_LOG("Own items: an object of %s is made", name->top);
            return Orig(mgr, path, request, &model, x);
        }
        return Orig(mgr, path, request, name, x);
    }
};

// eui::MessageString. The game's has a copy constructor, so it is returned through
// a pointer in x8; this one must have one too.
struct MessageString {
    const char16_t* text;
    int32_t length;
    MessageString(const char16_t* t, int32_t n) : text(t), length(n) {}
    MessageString(const MessageString& o) : text(o.text), length(o.length) {}
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(FindMessageHook) {
    static MessageString Callback(const void* set, const char* label) {
        const char16_t* text = FindText(label);
        if (!text) text = Notice::FindText(label);
        if (!text) {
            const MessageString found = Orig(set, label);
            if (const char16_t* said = found.text ? Talk::Instead(set, label, found.length) : nullptr) {
                int32_t n = 0;
                while (said[n]) ++n;
                static unsigned s_Said = 0;
                if (s_Said < 60) { ++s_Said; WIIXL_LOG("Talk: nonsense for '%s'", label); }
                return MessageString(said, n);
            }
            static unsigned s_Logged = 0;
            if (!found.text && s_Logged < 200) { ++s_Logged; WIIXL_LOG("Text: no '%s'", label ? label : "(null)"); }
            return found;
        }
        if (StartsWith(label, kBabbleLabel)) Skip::LetRead();
        int32_t n = 0;
        while (text[n]) ++n;
        return MessageString(text, n);
    }
};

// makeItemIconPath(name, out, number), makePouchItemIconPath(item, out). An
// inventory item's name is a SafeString at +0x28.
WIIXL_HOOK_DEFINE_TRAMPOLINE(IconHook) {
    static void Callback(const PlainSafeString* name, void* out, int n) {
        PlainSafeString icon;
        const int own = Ours(name);
        Orig(own >= 0 && MakeString(icon, Own(static_cast<unsigned>(own)).icon) ? &icon : name, out, n);
    }
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(PouchIconHook) {
    static void Callback(uintptr_t item, void* out) {
        const uintptr_t make = WiiXLaunch::ResolveTarget(0x00aa3b50);
        const int own = make && Plausible(item) ? Ours(reinterpret_cast<const PlainSafeString*>(item + 0x28)) : -1;
        PlainSafeString icon;
        if (own < 0 || !MakeString(icon, Own(static_cast<unsigned>(own)).icon)) return Orig(item, out);
        reinterpret_cast<void (*)(const PlainSafeString*, void*, int)>(make)(&icon, out, -1);
    }
};

}  // namespace impl

inline void Init() {
    impl::ActorRowHook::Install(0x00d2e880, 0);
    impl::TagHook::Install(0x00d2f900, 0);
    impl::AllocParamHook::Install(0x01169d1c, 0);
    impl::ActorPackHook::Install(0x0116a444, 0);
    impl::FindMessageHook::Install(0x00be4e88, 0);
    impl::IconHook::Install(0x00aa3b50, 0);
    impl::PouchIconHook::Install(0x00aa3ea0, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::OwnItems
