#pragma once
// The tracker's pictures, 48 x 48 each, in the atlas' rows from 512 on.
//
// They come from the player's own game files, as the letters do (ui_font.hpp):
//   content:/UI/StockItem/<item>.sbitemico   an item's icon: a Yaz0 file with one texture
//                                            of 144 x 144, r g b a
//   content:/Pack/Bootup.pack                in it Layout/Common.sblarc, 6.3 MB of Yaz0 that
//                                            unpack to 33 MB. All the symbols of the menus and
//                                            the map are there, the Divine Beasts and the Spirit
//                                            Orb (kokufuku) among them.
// The second one is unpacked as a stream that keeps only the bytes wanted: a window of 4 KB
// is all Yaz0 looks back on. Where they are depends on the game's version (game/layout.hpp),
// and a checksum says whether they are right. A picture that can't be had is drawn as a plain shape (tracker.hpp).
//
// Loader::Step() does a little at a time, one call for each drawn picture, so nothing stalls.
#include <cstdint>
#include "own_items.hpp"
#include "text_util.hpp"
#include "ui_font.hpp"

namespace Rando::Icons {

enum Pic : uint8_t {
    kAbility0 = 0,                                       // in the order of enum Ability
    kBombs = kAbilityCount, kMagnesis, kStasis, kCryonis,
    kGlider, kSword, kCamera, kSoul0,                    // the Champions' weapons, as beasts are ordered
    kBeast0 = kSoul0 + 4, kOrb = kBeast0 + 4, kPicCount
};
inline constexpr Pic Of(Ability a) { return static_cast<Pic>(a); }

inline constexpr int kSize = 48, kCell = 50, kPerRow = Ui::kAtlasW / kCell, kTopRow = 512;
static_assert(kTopRow + (kPicCount + kPerRow - 1) / kPerRow * kCell <= Ui::kAtlasH);
inline constexpr Ui::Region Place(unsigned pic) {
    return {static_cast<int16_t>(pic % kPerRow * kCell + 1), static_cast<int16_t>(kTopRow + pic / kPerRow * kCell + 1), kSize, kSize};
}

// The item whose icon it is; null: one of the symbols.
inline const char* ItemOf(unsigned pic) {
    static constexpr const char* kOthers[] = {
        "Obj_RemoteBombBall", "Obj_Magnetglove", "Obj_StopTimer", "Obj_IceMaker", "PlayerStole2", "Weapon_Sword_070", "Obj_Camera",
        "Weapon_Bow_028", "Weapon_Spear_050", "Weapon_Lsword_054", "Weapon_Sword_052"};
    static_assert(sizeof(kOthers) / sizeof(kOthers[0]) == kBeast0 - kBombs);
    if (pic < kAbilityCount) return Own(kFirstAbility + pic).icon;
    return pic < kBeast0 ? kOthers[pic - kBombs] : nullptr;
}

// ---- textures -------------------------------------------------------------

// Where the block (x, y) is in a texture laid out for the graphics chip: `row` bytes in a
// row of blocks, `size` bytes a block, 2^high rows of eight on top of each other.
inline uint32_t BlockAt(uint32_t x, uint32_t y, uint32_t row, uint32_t size, uint32_t high) {
    const uint32_t wide = (row + 63) / 64, tall = 1u << high, xb = x * size;
    const uint32_t gob = (y / 8 / tall) * wide * tall + (xb / 64) * tall + (y / 8) % tall, xi = xb % 64, yi = y % 8;
    return gob * 512 + (xi / 32) * 256 + (yi / 2) * 64 + (xi % 32) / 16 * 32 + (yi % 2) * 16 + xi % 16;
}

struct Pixel { uint32_t r, g, b, a; };

// Shrinks w x w pixels to a cell: 48 x 48 with a clear edge, r g b a.
template <class Get>
inline void Shrink(uint8_t* cell, uint32_t w, Get&& get) {
    for (int y = 0; y < kCell; ++y)
        for (int x = 0; x < kCell; ++x) {
            const bool edge = x == 0 || y == 0 || x > kSize || y > kSize;
            const uint32_t cx = static_cast<uint32_t>(x < 1 ? 0 : x > kSize ? kSize - 1 : x - 1), cy = static_cast<uint32_t>(y < 1 ? 0 : y > kSize ? kSize - 1 : y - 1);
            // In 48ths of a pixel, so it works for any width.
            const uint32_t x0 = cx * w, x1 = x0 + w, y0 = cy * w, y1 = y0 + w;
            uint64_t s[4] = {}, plain[3] = {}, all = 0;
            for (uint32_t py = y0 / kSize; py * kSize < y1; ++py)
                for (uint32_t px = x0 / kSize; px * kSize < x1; ++px) {
                    const uint32_t l = px * kSize > x0 ? px * kSize : x0, r = (px + 1) * kSize < x1 ? (px + 1) * kSize : x1;
                    const uint32_t t = py * kSize > y0 ? py * kSize : y0, b = (py + 1) * kSize < y1 ? (py + 1) * kSize : y1;
                    const uint64_t part = static_cast<uint64_t>(r - l) * (b - t);
                    const Pixel p = get(px, py);
                    s[0] += part * p.r * p.a; s[1] += part * p.g * p.a; s[2] += part * p.b * p.a; s[3] += part * p.a;
                    plain[0] += part * p.r; plain[1] += part * p.g; plain[2] += part * p.b; all += part;
                }
            uint8_t* o = cell + (y * kCell + x) * 4;
            for (int c = 0; c < 3; ++c) o[c] = static_cast<uint8_t>(s[3] ? s[c] / s[3] : all ? plain[c] / all : 0);
            o[3] = edge || !all ? 0 : static_cast<uint8_t>(s[3] / all);
        }
}

// The unpacked .sbitemico: its texture's data starts at 0x2000.
inline constexpr uint32_t kIconWidth = 144, kIconData = 0x2000, kIconBytes = 147456;
inline bool ItemIcon(const uint8_t* file, uint32_t n, uint8_t* cell) {
    const Ui::impl::View v{file, n};
    const int64_t bntx = v.Find(0, "BNTX"), t = bntx < 0 ? -1 : v.Find(static_cast<uint64_t>(bntx), "BRTI");
    if (t < 0 || v.U32(t + 0x1c) >> 8 != 0x0b || v.U32(t + 0x24) != kIconWidth || v.U32(t + 0x28) != kIconWidth) return false;     // r g b a, 8 bits each
    const uint32_t high = v.U32(t + 0x34);
    const uint64_t at = static_cast<uint64_t>(bntx) + v.U32(static_cast<uint64_t>(bntx) + v.U32(t + 0x70));
    if (high > 5 || !v.Has(at, kIconBytes)) return false;
    Shrink(cell, kIconWidth, [&](uint32_t x, uint32_t y) {
        const uint64_t o = at + BlockAt(x, y, kIconWidth * 4, 4, high);
        return v.Has(o, 4) ? Pixel{file[o], file[o + 1], file[o + 2], file[o + 3]} : Pixel{};
    });
    return true;
}

// ---- the symbols ----------------------------------------------------------

struct Wanted { uint32_t size, crc; };                   // the same in every version of the game
inline constexpr Wanted kWanted[2] = {
    {0x1000, 0x671214dc},                                // Nt_FadeIconKokufuku_00^d: 64 x 64, a byte a pixel
    {0x8000, 0x77e19cfa},                                // Nt_IconSinJuNewMapL_00^s - 03: 120 x 120, BC4
};
struct Places { uint32_t at[2]; };                       // in the unpacked Common.sblarc, the later one last
inline constexpr uint32_t kSymbolBytes = 0x9000;
inline constexpr uint8_t kSymbolOf[4] = {2, 1, 0, 3};    // Medoh, Ruta, Rudania, Naboris

inline uint32_t Bc4(const uint8_t* p, uint32_t i) {
    const uint32_t a = p[0], b = p[1];
    uint64_t v = 0;
    for (int k = 0; k < 6; ++k) v |= static_cast<uint64_t>(p[2 + k]) << (8 * k);
    const uint32_t c = static_cast<uint32_t>(v >> (3 * i)) & 7;
    if (c == 0) return a;
    if (c == 1) return b;
    if (a > b) return ((8 - c) * a + (c - 1) * b) / 7;
    return c == 6 ? 0 : c == 7 ? 255 : ((6 - c) * a + (c - 1) * b) / 5;
}
inline void Symbol(const uint8_t* got, unsigned pic, uint8_t* cell) {        // white, to be coloured when drawn
    if (pic == kOrb) return Shrink(cell, 64, [&](uint32_t x, uint32_t y) { return Pixel{255, 255, 255, got[BlockAt(x, y, 64, 1, 3)]}; });
    const uint8_t* t = got + kWanted[0].size + 0x2000u * kSymbolOf[pic - kBeast0];
    Shrink(cell, 120, [&](uint32_t x, uint32_t y) { return Pixel{255, 255, 255, Bc4(t + BlockAt(x / 4, y / 4, 30 * 8, 8, 2), y % 4 * 4 + x % 4)}; });
}

// Unpacks Yaz0 piece by piece and keeps only what is in kWanted, one after the other.
class Stream {
public:
    void Start(uint8_t* keep, const Places& places) { *this = Stream(); m_Keep = keep; m_Places = places; }
    uint32_t Out() const { return m_Out; }
    bool Bad() const { return m_Bad; }
    bool Done() const { return m_Bad || m_Out >= m_Places.at[1] + kWanted[1].size; }
    void Feed(const uint8_t* p, uint32_t n) {
        for (uint32_t i = 0; i < n && !Done(); ++i) {
            const uint8_t c = p[i];
            switch (m_At) {
                case Head:
                    if (m_Head < 4 && c != static_cast<uint8_t>("Yaz0"[m_Head])) m_Bad = true;
                    if (++m_Head == 16) m_At = Code;
                    break;
                case Code: m_Bits = c; m_Left = 8; Next(); break;
                case Plain: Emit(c); Next(); break;
                case Pair: m_Pair = c; m_At = Pair2; break;
                case Pair2:
                    m_Back = ((m_Pair & 15u) << 8 | c) + 1;
                    if (m_Pair >> 4) Copy((m_Pair >> 4) + 2u); else m_At = Long;
                    break;
                case Long: Copy(c + 0x12u); break;
            }
        }
    }

private:
    enum At : uint8_t { Head, Code, Plain, Pair, Pair2, Long };
    void Next() {
        if (!m_Left) { m_At = Code; return; }
        m_At = m_Bits & 0x80 ? Plain : Pair;
        m_Bits = static_cast<uint8_t>(m_Bits << 1);
        --m_Left;
    }
    void Emit(uint8_t c) {
        m_Window[m_Out & 4095] = c;
        uint32_t to = 0;
        for (int i = 0; i < 2; ++i) { const uint32_t at = m_Out - m_Places.at[i]; if (at < kWanted[i].size) m_Keep[to + at] = c; to += kWanted[i].size; }
        ++m_Out;
    }
    void Copy(uint32_t n) {
        if (m_Back > m_Out) { m_Bad = true; return; }
        while (n--) Emit(m_Window[(m_Out - m_Back) & 4095]);
        Next();
    }
    uint8_t* m_Keep = nullptr;
    Places m_Places = {};
    uint32_t m_Out = 0, m_Back = 0;
    At m_At = Head;
    uint8_t m_Head = 0, m_Bits = 0, m_Left = 0, m_Pair = 0;
    bool m_Bad = false;
    uint8_t m_Window[4096] = {};
};

// Where a file is in a SARC archive, from the archive's first bytes.
inline bool InArchive(const uint8_t* head, uint32_t n, const char* name, uint32_t& at, uint32_t& size) {
    const Ui::impl::View s{head, n};
    if (!s.Tag(0, "SARC") || !s.Tag(0x14, "SFAT")) return false;
    const uint32_t count = s.U16(0x1a), mult = s.U32(0x1c);
    uint32_t h = 0;
    for (const char* c = name; *c; ++c) h = h * mult + static_cast<uint8_t>(*c);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t e = 0x20 + 16 * i;
        if (!s.Has(e, 16) || s.U32(e) != h) continue;
        at = s.U32(0x0c) + s.U32(e + 8);
        size = s.U32(e + 12) - s.U32(e + 8);
        return true;
    }
    return false;
}

// ---- loading --------------------------------------------------------------

// Files: bool Whole(const char* path, uint8_t* to, uint32_t most, uint32_t& size)
//        bool Part(const char* path, uint32_t at, uint8_t* to, uint32_t size)
// Put(x, y, w, h, pixels) puts a finished cell in the texture.
class Loader {
public:
    bool Has(unsigned pic) const { return m_Has >> pic & 1; }
    bool Finished() const { return m_Next >= kPicCount; }
    unsigned Count() const { unsigned n = 0; for (unsigned i = 0; i < kPicCount; ++i) n += Has(i); return n; }

    template <class Files, class PutCell>
    void Step(Files&& files, PutCell&& put, const Places& places) {
        if (Finished()) return;
        if (const char* item = ItemOf(m_Next)) {
            uint32_t n = 0;
            Str<96> path;
            path.Add("UI/StockItem/").Add(item).Add(".sbitemico");
            const uint32_t size = files.Whole(path.s, m_File, sizeof(m_File), n) ? Ui::impl::Yaz0(m_File, n, m_Raw, sizeof(m_Raw)) : 0;
            Finish(size && ItemIcon(m_Raw, size, m_Cell), put);
            return;
        }
        static constexpr const char* kPack = "Pack/Bootup.pack";
        if (!m_Size) {                                   // m_Raw is free now: it takes the symbols
            if (!files.Part(kPack, 0, m_File, 0x2000) || !InArchive(m_File, 0x2000, "Layout/Common.sblarc", m_At, m_Size) || !m_Size) return GiveUp();
            m_Stream.Start(m_Raw, places);
        }
        if (!m_Stream.Done()) {
            const uint32_t n = m_Size < sizeof(m_File) ? m_Size : static_cast<uint32_t>(sizeof(m_File));
            if (!n || !files.Part(kPack, m_At, m_File, n)) return GiveUp();
            m_At += n; m_Size -= n;
            m_Stream.Feed(m_File, n);
            if (m_Stream.Bad() || (!m_Size && !m_Stream.Done())) GiveUp();
            if (!m_Size) m_Size = 1;
            return;
        }
        const Wanted& w = kWanted[m_Next == kOrb ? 0 : 1];
        const bool ok = Crc32(m_Raw + (m_Next == kOrb ? 0 : kWanted[0].size), w.size) == w.crc;
        if (ok) Symbol(m_Raw, m_Next, m_Cell);
        Finish(ok, put);
    }

private:
    void GiveUp() { m_Next = kPicCount; }
    template <class PutCell>
    void Finish(bool ok, PutCell&& put) {
        const Ui::Region r = Place(m_Next);
        if (ok && put(static_cast<unsigned>(r.x - 1), static_cast<unsigned>(r.y - 1), static_cast<unsigned>(kCell), static_cast<unsigned>(kCell), static_cast<const uint8_t*>(m_Cell)))
            m_Has |= 1ull << m_Next;
        ++m_Next;
        if (m_Next == static_cast<unsigned>(Ability::Jump)) ++m_Next;      // part of Climbing
    }
    static_assert(kPicCount <= 64);
    uint64_t m_Has = 0;
    unsigned m_Next = 0;
    uint32_t m_At = 0, m_Size = 0;
    Stream m_Stream;
    uint8_t m_File[64 * 1024], m_Raw[164 * 1024], m_Cell[kCell * kCell * 4];
    static_assert(sizeof(m_Raw) >= kSymbolBytes);
};

}  // namespace Rando::Icons
