#pragma once
// What the randomizer's file of a save slot is, and what the next save writes there. The rules need nothing of the game, so tests/data_test.cpp can
// try them with a disk that fails.
//
// A file this build can't use is kept and written back as it was. One that could not be read is still whole: the next save tries it once more, and
// leaves it alone if that fails, too.
#include <cstdint>
#include "common.hpp"
#include "run_state.hpp"
#if CONSOLE_BUILD
#include "base/files.hpp"
#endif

namespace Rando {

enum class SlotRead : uint8_t { Read, Missing, Failed };   // Failed: there is one, or there may be

// Disk: SlotRead Read(path, to, most, size&), which fails for a file longer than `most`; bool Write(path, from, size), where size 0 only empties a file.
template <typename Disk>
class SlotFile {
public:
    Disk disk;

    // Fills `r`, or clears it.
    LoadResult Load(const char* path, Run& r) {
        Forget();
        const SlotRead how = disk.Read(path, m_File, kRunFileMax, m_Size);
        if (how != SlotRead::Read) m_Size = 0;
        const LoadResult res = how == SlotRead::Failed ? LoadResult::Unread : DeserializeRun(m_File, m_Size, r);
        if (res == LoadResult::Ok || res == LoadResult::OkOlder || res == LoadResult::OkNewer) return res;
        ClearRun(r);
        if (res == LoadResult::Unread) m_Unread.Add(path);
        else Keep();
        return res;
    }
    // Writes the run being played; without one, what Load() couldn't use. False: this save has no randomizer data now, or still what can't be read.
    bool Save(const char* path, const Run& r) {
        if (r.active) {
            m_Size = SerializeRun(r, m_File, kRunFileMax);
            return disk.Write(path, m_File, m_Size) && m_Size;
        }
        if (Unread()) {
            if (disk.Read(m_Unread.s, m_File, kRunFileMax, m_Size) != SlotRead::Read) {
                m_Size = 0;
                if (!Eq(m_Unread.s, path)) disk.Write(path, m_File, 0);        // another slot: its file belongs to the save that is being replaced
                return false;
            }
            Keep();
            m_Unread.Clear();
        }
        m_Size = m_KeptSize;
        return disk.Write(path, m_Kept, m_Size);
    }
    void Forget() { m_KeptSize = 0; m_Unread.Clear(); }
    bool Unread() const { return m_Unread.n != 0; }        // the save being played has a file that could not be read
    uint32_t Size() const { return m_Size; }               // of what was read or written last

private:
    void Keep() {
        for (uint32_t i = 0; i < m_Size; ++i) m_Kept[i] = m_File[i];
        m_KeptSize = m_Size;
    }

    uint8_t m_File[kRunFileMax] = {}, m_Kept[kRunFileMax] = {};
    uint32_t m_Size = 0, m_KeptSize = 0;
    Str<64> m_Unread;                                      // its path
};

#if CONSOLE_BUILD
// Not base::ReadWhole and WriteWhole: those are for the SD card. This file is a part of the game's save, which the system keeps or drops as a whole
// when the game commits it; a second file to be safe would only be in the way.
struct SaveDisk {
    SlotRead Read(const char* path, uint8_t* to, uint32_t most, uint32_t& n) {
        nn::fs::FileHandle h{};
        n = 0;
        if (const uint32_t rc = nn::fs::OpenFile(&h, path, nn::fs::kOpenRead)) return rc == nn::fs::kPathNotFound ? SlotRead::Missing : SlotRead::Failed;
        long size = 0;
        const bool ok = nn::fs::GetFileSize(&size, h) == 0 && size >= 0 && size <= static_cast<long>(most) &&
                        (!size || nn::fs::ReadFile(h, 0, to, static_cast<unsigned long>(size)) == 0);
        nn::fs::CloseFile(h);
        if (ok) n = static_cast<uint32_t>(size);
        return ok ? SlotRead::Read : SlotRead::Failed;
    }
    bool Write(const char* path, const uint8_t* from, uint32_t n) {
        nn::fs::FileHandle h{};
        if (const uint32_t rc = nn::fs::OpenFile(&h, path, nn::fs::kOpenWrite)) {
            if (!n) return rc == nn::fs::kPathNotFound;        // nothing there to empty
            if (nn::fs::CreateFile(path, n) != 0 || nn::fs::OpenFile(&h, path, nn::fs::kOpenWrite) != 0) return false;
        }
        bool ok = nn::fs::SetFileSize(h, n) == 0;
        if (ok && n) ok = nn::fs::WriteFile(h, 0, from, n, nn::fs::kFlush) == 0;
        ok = nn::fs::FlushFile(h) == 0 && ok;
        nn::fs::CloseFile(h);
        return ok;
    }
};
inline SlotFile<SaveDisk> g_SlotFile;                      // of the save being played
#endif

}  // namespace Rando
