#pragma once
// Changing the game's texts where nothing can be hooked that finds them (version 1.6.0).
//
// There the search for a text by its label is a part of each of the 34 functions that need one. All of them
// ask for the message file first, and read these things of it: file +0x18 the list of its blocks, +0x20 and +0x24
// which are the labels (LBL1) and the texts (TXT2). So they are handed a file of ours: its labels are those of the
// game's and our own behind them. And between finding a label and reading where its text is, all of them call one
// function (MessageSet_textSize). Only then is the text put there: the game's own, or what stands instead of it now.
//
//   labels   groups, then for each { how many, where }, then { length, letters, number }...
//   texts    how many, then where each of them is: counted upwards from here in 32 bits, so the texts
//            themselves have to come behind all the copies in memory. They stay there for as long as
//            kTexts bytes last, some 2000 texts; the game keeps pointers to those it shows.
#include <atomic>
#include <cstdint>
#include <cstring>

namespace Rando {

class MessageCopies {
public:
    static constexpr unsigned kLarge = 64 * 1024, kSmall = 10 * 1024, kSmallCount = 14, kTexts = 256 * 1024, kMostOwn = 80;

    // `set` is what the game's getMessageSet returned, 0: there is no such file, and it only has labels of ours.
    // Null: it isn't what was expected, or doesn't fit. One caller at a time.
    const void* Of(uintptr_t set, const char* const* own, unsigned ownCount) {
        Source from;
        if (!Read(set, from)) return nullptr;
        Copy* oldest = nullptr;
        for (Copy& c : m_Copies) {
            if (c.used && c.from == from) { c.used = ++m_Clock; return c.set; }
            if (!oldest || c.used < oldest->used) oldest = &c;
        }
        const uint32_t need = Size(from, own, ownCount);
        if (!need || need > kLarge) return nullptr;
        if (need > kSmall) oldest = &m_Copies[0];
        else if (oldest == &m_Copies[0]) { oldest = &m_Copies[1]; for (Copy& c : m_Copies) if (&c != m_Copies && c.used < oldest->used) oldest = &c; }
        oldest->used = 0;
        Fill(*oldest, from, own, ownCount);
        oldest->used = ++m_Clock;
        return oldest->set;
    }

    // Is it one of ours? Then this is the game's own, else 0.
    bool IsOurs(const void* set) const { return Which(set) >= 0; }
    uintptr_t Original(const void* set) const { return m_Copies[Which(set)].from.set; }
    // The label of its text number `index`, null: there is none.
    const char* Label(const void* set, uint32_t index) const {
        const Copy& c = m_Copies[Which(set)];
        return index < c.count && c.labelAt[index] ? c.names + c.labelAt[index] : nullptr;
    }
    // The game's own text, null: the label is ours.
    const char16_t* Text(const void* set, uint32_t index) const {
        const Source& s = m_Copies[Which(set)].from;
        return index < s.count ? reinterpret_cast<const char16_t*>(s.texts + U32(s.texts + 4 + 4 * index)) : nullptr;
    }
    // What the game reads next as text number `index`: size bytes, and 0 behind them.
    void Put(const void* set, uint32_t index, const char16_t* text, uint32_t size) {
        Copy& c = m_Copies[Which(set)];
        if (index >= c.count || size + 16 > kTexts / 4) return;
        const uint32_t now = m_Written.load(std::memory_order_relaxed), was = c.at[index];
        if (was && now - was < kTexts / 2) {                                       // still there, and not for long only
            const uint8_t* old = m_Texts + (was - 1) % kTexts;
            if (std::memcmp(old, text, size) == 0 && !old[size] && !old[size + 1] && c.size[index] == size) return;
        }
        const uint32_t room = (size + 2 + 7) & ~7u;
        uint32_t at = m_Written.load(std::memory_order_relaxed), start;
        do {
            start = at;
            if (start % kTexts + room > kTexts) start += kTexts - start % kTexts;
        } while (!m_Written.compare_exchange_weak(at, start + room));
        uint8_t* to = m_Texts + start % kTexts;
        std::memcpy(to, text, size);
        std::memset(to + size, 0, room - size);
        c.size[index] = size;
        c.at[index] = start + 1;
        Store(reinterpret_cast<uint32_t*>(c.texts) + 1 + index, static_cast<uint32_t>(to - c.texts));
    }

private:
    static uint32_t U32(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
    static uint64_t U64(uintptr_t p) { uint64_t v; std::memcpy(&v, reinterpret_cast<const void*>(p), 8); return v; }
    static void Store(uint32_t* p, uint32_t v) { std::atomic_ref<uint32_t>(*p).store(v, std::memory_order_release); }
    static uint32_t Hash(const char* s) { uint32_t h = 0; while (*s) h = h * 0x492 + static_cast<uint8_t>(*s++); return h; }
    static unsigned Length(const char* s) { unsigned n = 0; while (s[n]) ++n; return n; }

    struct Source {
        uintptr_t set = 0, file = 0;
        const uint8_t* labels = nullptr;
        const uint8_t* texts = nullptr;
        uint32_t groups = 1, count = 0;
        bool operator==(const Source& o) const { return set == o.set && file == o.file && labels == o.labels && texts == o.texts; }
    };
    struct Copy {
        Source from;
        uint64_t used = 0;
        uint32_t count = 0;
        const char* names = nullptr;                                               // the labels, each with a 0 behind it
        uint32_t* labelAt = nullptr;                                               // in those
        uint32_t* at = nullptr;                                                    // when its text was put there, 0: never
        uint32_t* size = nullptr;
        uint8_t* texts = nullptr;                                                  // the block the game sees
        alignas(8) uint8_t set[0x18], file[0x40], blocks[2][0x18];
    };

    static bool Read(uintptr_t set, Source& s) {
        if (!set) return true;
        s.set = set;
        s.file = U64(set + 8);
        if (!s.file || *reinterpret_cast<const uint8_t*>(s.file + 0x10) != 1) return false;       // not UTF-16
        int32_t labels, texts;
        std::memcpy(&labels, reinterpret_cast<const void*>(s.file + 0x20), 4);
        std::memcpy(&texts, reinterpret_cast<const void*>(s.file + 0x24), 4);
        const uintptr_t list = U64(s.file + 0x18);
        if (labels < 0 || texts < 0 || labels > 16 || texts > 16 || !list) return false;
        s.labels = reinterpret_cast<const uint8_t*>(U64(list + 0x18 * static_cast<unsigned>(labels)));
        s.texts = reinterpret_cast<const uint8_t*>(U64(list + 0x18 * static_cast<unsigned>(texts)));
        if (!s.labels || !s.texts) return false;
        s.groups = U32(s.labels);
        s.count = U32(s.texts);
        return s.groups && s.groups < 4096 && s.count < 8192;
    }
    // f(name, length, number) for each label of the game's in a group
    template <class F> static bool Each(const Source& s, uint32_t group, F&& f) {
        if (!s.labels) return true;
        const uint32_t n = U32(s.labels + 4 + 8 * group);
        const uint8_t* p = s.labels + U32(s.labels + 8 + 8 * group);
        if (n > 8192) return false;
        for (uint32_t i = 0; i < n; ++i, p += 5 + p[0]) f(p + 1, p[0], U32(p + 1 + p[0]));
        return true;
    }
    static uint32_t Size(const Source& s, const char* const* own, unsigned ownCount) {
        if (ownCount > kMostOwn) return 0;
        const uint32_t count = s.count + ownCount;
        uint32_t letters = 0, labels = ownCount;
        for (uint32_t g = 0; g < s.groups; ++g) if (!Each(s, g, [&](const uint8_t*, unsigned n, uint32_t) { letters += n; ++labels; })) return 0;
        for (unsigned i = 0; i < ownCount; ++i) letters += Length(own[i]);
        // the labels; their names; labelAt, at and size; the texts' block
        return 4 + 8 * s.groups + letters + 5 * labels + 3 + 1 + letters + labels + 7 + 4 * 3 * count + 4 + 4 * count;
    }
    void Fill(Copy& c, const Source& s, const char* const* own, unsigned ownCount) {
        uint8_t* p = Data(static_cast<unsigned>(&c - m_Copies));
        auto put = [](uint8_t* to, uint32_t v) { std::memcpy(to, &v, 4); };
        c.from = s;
        c.count = s.count + ownCount;
        // 1. the labels
        uint8_t* const labels = p;
        put(labels, s.groups);
        p += 4 + 8 * s.groups;
        uint32_t letters = 0, all = ownCount;
        for (uint32_t g = 0; g < s.groups; ++g) {
            uint32_t n = 0;
            put(labels + 8 + 8 * g, static_cast<uint32_t>(p - labels));
            auto one = [&](const void* name, unsigned len, uint32_t number) {
                *p = static_cast<uint8_t>(len);
                std::memcpy(p + 1, name, len);
                put(p + 1 + len, number);
                p += 5 + len; ++n; letters += len;
            };
            Each(s, g, [&](const uint8_t* name, unsigned len, uint32_t number) { one(name, len, number); ++all; });
            for (unsigned i = 0; i < ownCount; ++i) if (Hash(own[i]) % s.groups == g) one(own[i], Length(own[i]), s.count + i);
            put(labels + 4 + 8 * g, n);
        }
        // 2. what we need to know of each
        p = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(p) + 3) & ~uintptr_t{3});
        c.labelAt = reinterpret_cast<uint32_t*>(p); p += 4 * c.count;
        c.at = reinterpret_cast<uint32_t*>(p); p += 4 * c.count;
        c.size = reinterpret_cast<uint32_t*>(p); p += 4 * c.count;
        c.texts = p; p += 4 + 4 * c.count;
        std::memset(c.labelAt, 0, static_cast<size_t>(p - reinterpret_cast<uint8_t*>(c.labelAt)));
        put(c.texts, c.count);
        c.names = reinterpret_cast<const char*>(p);
        uint32_t k = 1;                                                            // 0: it has none
        *p = 0;
        auto name = [&](const void* text, unsigned len, uint32_t number) {
            if (number >= c.count) return;
            c.labelAt[number] = k;
            std::memcpy(p + k, text, len);
            p[k + len] = 0;
            k += len + 1;
        };
        for (uint32_t g = 0; g < s.groups; ++g) Each(s, g, [&](const uint8_t* text, unsigned len, uint32_t number) { name(text, len, number); });
        for (unsigned i = 0; i < ownCount; ++i) name(own[i], Length(own[i]), s.count + i);
        // 3. what leads there
        if (s.set) {
            std::memcpy(c.set, reinterpret_cast<const void*>(s.set), sizeof(c.set));
            std::memcpy(c.file, reinterpret_cast<const void*>(s.file), sizeof(c.file));
        } else {
            std::memset(c.set, 0, sizeof(c.set));
            std::memset(c.file, 0, sizeof(c.file));
            c.file[0x10] = 1;
        }
        std::memset(c.blocks, 0, sizeof(c.blocks));
        auto pointer = [](uint8_t* to, const void* v) { std::memcpy(to, &v, 8); };
        pointer(c.blocks[0], labels);
        pointer(c.blocks[1], c.texts);
        pointer(c.file + 0x18, c.blocks);
        put(c.file + 0x20, 0);
        put(c.file + 0x24, 1);
        pointer(c.set + 8, c.file);
        put(c.set + 0x10, c.count);
    }
    int Which(const void* set) const {
        const uintptr_t p = reinterpret_cast<uintptr_t>(set), first = reinterpret_cast<uintptr_t>(m_Copies);
        return p >= first && p < first + sizeof(m_Copies) ? static_cast<int>((p - first) / sizeof(Copy)) : -1;
    }
    uint8_t* Data(unsigned copy) { return copy ? m_Small[copy - 1] : m_Large; }

    Copy m_Copies[1 + kSmallCount];
    uint64_t m_Clock = 0;
    alignas(8) uint8_t m_Large[kLarge], m_Small[kSmallCount][kSmall];
    std::atomic<uint32_t> m_Written{0};
    alignas(8) uint8_t m_Texts[kTexts];                                            // behind everything else
};

}  // namespace Rando
