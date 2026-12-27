// message_copies.hpp with the game's own message files: every text is still found, and ours are, too.
//   message_test <folder with .msbt files>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "rando/chest_table.hpp"
#include "rando/message_copies.hpp"

// Unlike check.hpp's it stops at once: what comes after would read where nothing is.
#define CHECK(x)                                          \
    do {                                                  \
        if (!(x)) {                                       \
            printf("FAILED line %d: %s\n", __LINE__, #x); \
            exit(1);                                      \
        }                                                 \
    } while (0)
using Copies = Rando::MessageCopies;

struct Loaded {    // as the game keeps one
    std::vector<uint8_t> data;
    struct {
        const uint8_t* at;
        uint64_t more[2];
    } blocks[4] = {};
    struct {
        uint64_t a, b;
        uint8_t encoding;
        uint8_t pad[7];
        const void* blocks;
        int32_t labels, texts;
        uint64_t rest[4];
    } file = {};
    struct {
        uint64_t vtable;
        const void* file;
        uint32_t count, x;
    } set = {};
};
static uint32_t U32(const uint8_t* p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

static bool Load(Loaded& m) {
    int n = 0;
    m.file.labels = m.file.texts = -1;
    for (size_t o = 0x20; o + 16 <= m.data.size() && n < 4;) {
        const uint8_t* b = m.data.data() + o;
        if (!memcmp(b, "LBL1", 4)) m.file.labels = n;
        if (!memcmp(b, "TXT2", 4)) m.file.texts = n;
        m.blocks[n++].at = b + 16;
        o = (o + 16 + U32(b + 4) + 15) & ~size_t{15};
    }
    if (m.file.labels < 0 || m.file.texts < 0) return false;
    m.file.encoding = m.data[0x0c];
    m.file.blocks = m.blocks;
    m.set.file = &m.file;
    m.set.count = U32(m.blocks[m.file.texts].at);
    return true;
}
// What the game does (1.6.0 0x136a7c4). ask: its call of MessageSet_textSize.
template <class F>
static const char16_t* Find(const void* set, const char* label, F&& ask) {
    const uintptr_t s = reinterpret_cast<uintptr_t>(set);
    auto u64 = [](uintptr_t p) {
        uintptr_t v;
        memcpy(&v, reinterpret_cast<const void*>(p), 8);
        return v;
    };
    const uintptr_t file = u64(s + 8);
    const uint8_t* lbl = reinterpret_cast<const uint8_t*>(u64(u64(file + 0x18) + 0x18 * *reinterpret_cast<const int32_t*>(file + 0x20)));
    uint32_t h = 0;
    for (const char* c = label; *c; ++c) h = h * 0x492 + static_cast<uint8_t>(*c);
    h %= U32(lbl);
    const uint32_t n = U32(lbl + 4 + 8 * h);
    const uint8_t* p = lbl + U32(lbl + 8 + 8 * h);
    const size_t len = strlen(label);
    for (uint32_t i = 0; i < n; ++i, p += 5 + p[0]) {
        if (p[0] != len || memcmp(p + 1, label, len)) continue;
        const uint32_t index = U32(p + 1 + len);
        ask(index);
        if (index >= *reinterpret_cast<const uint32_t*>(s + 0x10)) return nullptr;
        const uint8_t* txt = reinterpret_cast<const uint8_t*>(u64(u64(file + 0x18) + 0x18 * *reinterpret_cast<const int32_t*>(file + 0x24)));
        if (index >= U32(txt)) return nullptr;
        return reinterpret_cast<const char16_t*>(txt + U32(txt + 4 + 4 * index));
    }
    return nullptr;
}
static std::vector<std::string> Labels(const Loaded& m) {
    std::vector<std::string> all;
    const uint8_t* lbl = m.blocks[m.file.labels].at;
    for (uint32_t g = 0; g < U32(lbl); ++g) {
        const uint8_t* p = lbl + U32(lbl + 8 + 8 * g);
        for (uint32_t i = 0; i < U32(lbl + 4 + 8 * g); ++i, p += 5 + p[0]) all.emplace_back(reinterpret_cast<const char*>(p + 1), p[0]);
    }
    return all;
}

int main(int argc, char** argv) {
    auto copies = std::make_unique<Copies>();
    static const char* const kOwn[] = {"Obj_Own_One_Name", "Obj_Own_One_Desc", "RandoTalk0", "9701"};
    static std::vector<std::string> s_Items;    // as inlined.hpp's NameLabels
    static std::vector<const char*> s_ItemLabels;
    for (unsigned i = Rando::ChestTable::kHintItem; i < Rando::ChestTable::kItemCount; ++i)
        for (const char* end : {"_Name", "_Desc"}) s_Items.push_back(std::string(Rando::ChestTable::kItemNames[i]) + end);
    for (const std::string& s : s_Items) s_ItemLabels.push_back(s.c_str());
    unsigned files = 0, texts = 0, left = 0;
    std::map<const void*, unsigned> used;
    if (argc > 1)
        for (const auto& e : std::filesystem::recursive_directory_iterator(argv[1])) {
            if (e.path().extension() != ".msbt" || e.path().stem() == "StaffRoll") continue;    // more labels than fit, and nothing of ours
            auto m = std::make_unique<Loaded>();
            std::ifstream f(e.path(), std::ios::binary);
            m->data.assign(std::istreambuf_iterator<char>(f), {});
            m->data.resize(m->data.size() + 16);
            if (!Load(*m)) continue;
            const bool item = e.path().stem() == "Item" && e.path().parent_path().stem() == "ActorType";
            const std::vector<const char*> own = item ? s_ItemLabels : std::vector<const char*>(kOwn, kOwn + 4);
            const void* c = copies->Of(reinterpret_cast<uintptr_t>(&m->set), own.data(), static_cast<unsigned>(own.size()));
            if (!c) {
                ++left;
                printf("left alone: %s\n", e.path().filename().string().c_str());
                continue;
            }
            CHECK(copies->IsOurs(c) && !copies->IsOurs(&m->set) && copies->Original(c) == reinterpret_cast<uintptr_t>(&m->set));
            CHECK(copies->Of(reinterpret_cast<uintptr_t>(&m->set), own.data(), static_cast<unsigned>(own.size())) == c);
            ++files;
            ++used[c];
            auto text = [&](uint32_t i) {    // its size as the file has it
                const uint8_t* txt = m->blocks[m->file.texts].at;
                const uint32_t from = U32(txt + 4 + 4 * i), to = i + 1 < U32(txt) ? U32(txt + 8 + 4 * i) : U32(txt - 12);
                return to - from - 2;
            };
            for (const std::string& l : Labels(*m)) {
                uint32_t size = 0;
                const char16_t* want = Find(&m->set, l.c_str(), [&](uint32_t i) { size = i < m->set.count ? text(i) : 0; });
                const char16_t* got = Find(c, l.c_str(), [&](uint32_t i) {
                    CHECK(copies->Label(c, i) && l == copies->Label(c, i));
                    if (const char16_t* t = copies->Text(c, i)) copies->Put(c, i, t, size);
                });
                CHECK(!want == !got);
                if (!want) continue;
                CHECK(want != got && !memcmp(want, got, size + 2));
                const char16_t* again = Find(c, l.c_str(), [&](uint32_t i) { copies->Put(c, i, copies->Text(c, i), size); });
                CHECK(again == got);    // not written twice
                const char16_t* other = Find(c, l.c_str(), [&](uint32_t i) { copies->Put(c, i, u"Something else", 28); });
                CHECK(!memcmp(other, u"Something else", 30));
                ++texts;
            }
            for (const char* one : own) {
                const char16_t* got = Find(c, one, [&](uint32_t i) {
                    CHECK(!strcmp(copies->Label(c, i), one) && !copies->Text(c, i));
                    copies->Put(c, i, u"Ours", 8);
                });
                CHECK(got && !memcmp(got, u"Ours", 10));
            }
            CHECK(!Find(c, "NoSuchLabel", [](uint32_t) {}));
            // its memory is used again: it has to look like another file
            m->set.file = nullptr;
            static std::vector<std::unique_ptr<Loaded>> s_Keep;
            s_Keep.push_back(std::move(m));
        }
    const void* none = copies->Of(0, kOwn, 2);    // a file the game doesn't have
    CHECK(none && !copies->Original(none));
    CHECK(Find(none, kOwn[1], [&](uint32_t i) { copies->Put(none, i, u"Said", 8); }) && !Find(none, "Else", [](uint32_t) {}));
    printf("messages: %u files, %u texts, %u left alone, %zu places used, %zu bytes\n", files, texts, left, used.size(), sizeof(Copies));
    CHECK(argc < 2 || (files > 600 && texts > 5000 && left == 0));
}
