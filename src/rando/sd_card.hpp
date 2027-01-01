#pragma once
// The SD card, for what works with any disk (PresetFiles, FallenFile): the tests give them another one.
#if CONSOLE_BUILD
#include <cstddef>
#include "base/files.hpp"

namespace Rando {

struct SdCard {
    bool Read(const char* path, char* to, size_t most, size_t& n) { return base::ReadWhole(path, to, most, n); }
    bool Missing(const char* path) { return base::IsMissing(path); }           // for sure, not only unreadable
    bool Write(const char* path, const char* from, size_t n) { return base::WriteWhole(path, from, n); }
    bool Move(const char* from, const char* to) { return base::MoveFile(from, to); }
    bool Remove(const char* path) { return base::RemoveFile(path); }
    void Folder(const char* path) { base::MakeFolder(path); }
    template <typename F> void List(const char* folder, F&& f) {
        base::ListFiles(folder, [](void* to, const char* name) { (*static_cast<F*>(to))(name); }, &f);
    }
};

}  // namespace Rando
#endif
