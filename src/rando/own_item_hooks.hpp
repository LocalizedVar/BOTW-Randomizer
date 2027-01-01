#pragma once
// Makes the randomizer's own items (own_items.hpp) real. The game has none of them, so it is told something wherever it asks about one: data and
// files are those of the Korok Seed, texts and icons are answered from here.
//
// The inventory and the save know them by their own names, so they never mix with Korok Seeds. On always: such an item in the inventory must work
// in any save. A save that holds one needs the mod; without it the name means nothing.
#include <cstdint>
#include <new>
#include "common.hpp"
#include "placement.hpp"
#if CONSOLE_BUILD
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "chests.hpp"
#include "notice.hpp"
#include "skip.hpp"
#include "talk.hpp"
#include "welcome.hpp"
#endif

namespace Rando::OwnItems {

// The actor whose data and files stand in for `name`; any other name stays as it is.
inline const char* Data(const char* name) { return FindOwn(name) >= 0 ? kItemNames[kSeedItem] : name; }

#if CONSOLE_BUILD

namespace impl {

using Chests::impl::MakeString;
using Chests::impl::PlainSafeString;

inline int Ours(const PlainSafeString* s) { return s ? FindOwn(s->top) : -1; }

// SCENE. An ability or a soul is found the way the Paraglider is, with its own tune and light: the game does that for items with this tag. It asks for
// it by name and, in the window that shows the item, in the item's row.
inline constexpr uint32_t kSpecialTag = 0x7025851a;
inline bool Special(const char* name) { const int own = FindOwn(name); return own >= 0 && (IsAbility(own) || IsSoul(own)); }

// DATA. The one way from an actor's name to its row of ActorInfo. Ours get the Korok Seed's, so to the inventory they are key items that stack and
// can't be sold or dropped.
inline base::Hook<bool(uintptr_t info, void* row, const char* name, bool log)> ActorRowHook;
inline bool OnActorRow(uintptr_t info, void* row, const char* name, bool log) {
    // The window that shows what was found: there it has the Paraglider's row.
    const bool shown = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) == base::At(game::return_ScreenMessageGet_onOpenStart);
    return ActorRowHook.original(info, row, shown && Special(name) ? kItemNames[kParagliderItem] : Data(name), log);
}
inline base::Hook<bool(uintptr_t info, const char* name, uint32_t tag)> TagHook;
inline bool OnTag(uintptr_t info, const char* name, uint32_t tag) { return (tag == kSpecialTag && Special(name)) || TagHook.original(info, name, tag); }
// FILES. An object of that name, should the game want to make one, loads the Korok Seed's.
inline base::Hook<uintptr_t(uintptr_t mgr, const char* name, bool* created)> AllocParamHook;
inline uintptr_t OnAllocParam(uintptr_t mgr, const char* name, bool* created) { return AllocParamHook.original(mgr, Data(name), created); }
inline const PlainSafeString* ModelOf(const PlainSafeString* name) {
    static const PlainSafeString s_Seed = MakeString(kItemNames[kSeedItem]);
    if (Ours(name) < 0) return name;
    base::Log("Own items: an object of %s is made", name->top);
    return &s_Seed;
}
inline base::Hook<bool(uintptr_t mgr, void* path, void* request, const PlainSafeString* name, uint32_t x)> ActorPackHook;
inline bool OnActorPack(uintptr_t mgr, void* path, void* request, const PlainSafeString* name, uint32_t x) {
    return ActorPackHook.original(mgr, path, request, ModelOf(name), x);
}
// Versions 1.0.0 and 1.6.0 make the path themselves, and the others have moved up by one.
inline base::Hook<bool(uintptr_t mgr, void* request, const PlainSafeString* name, uint32_t x)> FirstActorPackHook;
inline bool OnFirstActorPack(uintptr_t mgr, void* request, const PlainSafeString* name, uint32_t x) {
    return FirstActorPackHook.original(mgr, request, ModelOf(name), x);
}

// eui::MessageString. The game's has a copy constructor, so it is returned through
// a pointer in x8; this one must have one too.
struct MessageString {
    const char16_t* text;
    int32_t length;
    MessageString(const char16_t* t, int32_t n) : text(t), length(n) {}
    MessageString(const MessageString& o) : text(o.text), length(o.length) {}
};
inline const char16_t* Instead(const void* set, const char* label, int length) {
    const char16_t* answer = Talk::Answer(set, label);
    if (answer) Skip::LetRead(Skip::impl::kLongRead);
    return answer ? answer : Talk::Instead(set, label, length);
}
// What is said for a label, null: the game's own text, if it has one (found, of `length` letters).
inline const char16_t* Say(const void* set, const char* label, bool found, int length) {
    const char16_t* text = FindText(label);
    if (!text) text = Notice::FindText(label);
    if (!text) text = Welcome::FindText(label);
    if (text) {
        if (StartsWith(label, kBabbleLabel) || Welcome::ToBeRead(label)) Skip::LetRead();
        return text;
    }
    static unsigned s_Said = 0, s_Logged = 0;
    text = found ? Instead(set, label, length) : nullptr;
    if (text && s_Said < 60) { ++s_Said; base::Log("Talk: something else for '%s'", label); }
    if (!found && s_Logged < 200) { ++s_Logged; base::Log("Text: no '%s'", label ? label : "(null)"); }
    return text;
}
// TEXT. Every text is looked up here by its label. "<item>_Name" and "_Desc" are answered, what people say while Link can't talk (talk.hpp), and the
// notices (notice.hpp).
#if WIIU_BUILD                                                                             // there the pointer to the answer is the second argument
inline base::Hook<void(const void* set, MessageString* out, const char* label)> FindMessageHook, FindMessageTooHook;
inline MessageString FindMessage(const void* set, const char* label) {
    MessageString found{nullptr, 0};
    FindMessageHook.original(set, &found, label);
    return found;
}
#else
inline base::Hook<MessageString(const void* set, const char* label)> FindMessageHook, FindMessageTooHook;
inline MessageString FindMessage(const void* set, const char* label) { return FindMessageHook.original(set, label); }    // (its copy does the same)
#endif
inline MessageString Answer(const void* set, const char* label) {
    const char16_t* text = FindText(label);
    if (!text && !Notice::FindText(label) && !Welcome::FindText(label)) {
        const MessageString found = FindMessage(set, label);
        text = Say(set, label, found.text != nullptr, found.length);
        if (!text) return found;
    } else {
        text = Say(set, label, false, 0);
    }
    int32_t n = 0;
    while (text[n]) ++n;
    return MessageString(text, n);
}
#if WIIU_BUILD
inline void OnFindMessage(const void* set, MessageString* out, const char* label) { new (out) MessageString(Answer(set, label)); }
#else
inline MessageString OnFindMessage(const void* set, const char* label) { return Answer(set, label); }
#endif

// ICON. Both get another item's name instead.
// makeItemIconPath(name, out, number), makePouchItemIconPath(item, out). An
// inventory item's name is a SafeString.
inline base::Hook<void(const PlainSafeString* name, void* out, int n)> IconHook;
inline void OnIcon(const PlainSafeString* name, void* out, int n) {
    const int own = Ours(name);
    if (own < 0) return IconHook.original(name, out, n);
    const PlainSafeString icon = MakeString(Own(static_cast<unsigned>(own)).icon);
    IconHook.original(&icon, out, n);
}
inline base::Hook<void(uintptr_t item, void* out)> PouchIconHook;
inline void OnPouchIcon(uintptr_t item, void* out) {
    const uintptr_t make = base::At(game::makeItemIconPath);
    const int own = make && Plausible(item) ? Ours(reinterpret_cast<const PlainSafeString*>(item + game::in::pouchItem::name)) : -1;
    if (own < 0) return PouchIconHook.original(item, out);
    const PlainSafeString icon = MakeString(Own(static_cast<unsigned>(own)).icon);
    reinterpret_cast<void (*)(const PlainSafeString*, void*, int)>(make)(&icon, out, -1);
}

}  // namespace impl

inline void Init() {
    impl::ActorRowHook.Set(game::InfoData_getActorIter, impl::OnActorRow);
    impl::TagHook.Set(game::InfoData_hasTag, impl::OnTag);
    impl::AllocParamHook.Set(game::ActorParamMgr_allocParam, impl::OnAllocParam);
    if (game::g_Column > game::k182)
        impl::FirstActorPackHook.Set(game::ActorParamMgr_requestLoadActorPack, impl::OnFirstActorPack);
    else impl::ActorPackHook.Set(game::ActorParamMgr_requestLoadActorPack, impl::OnActorPack);
    if (game::Has(game::MessageSet_findMessageToo)) impl::FindMessageTooHook.Set(game::MessageSet_findMessageToo, impl::OnFindMessage);
    impl::FindMessageHook.Set(game::MessageSet_findMessage, impl::OnFindMessage);
    impl::IconHook.Set(game::makeItemIconPath, impl::OnIcon);
    impl::PouchIconHook.Set(game::makePouchItemIconPath, impl::OnPouchIcon);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::OwnItems
