#include "files.hpp"
#include "../game/addresses.hpp"
#include "hook.hpp"
#include "log.hpp"

namespace base {
namespace {

uint32_t g_State = 0;                          // 0 not yet, 1 being mounted, 2 ready, 3 no SD card

// The game's own OpenFile goes through here, and through nothing but the first call's work.
uint32_t OnGameOpensFile(nn::fs::FileHandle* out, const char* path, int mode) {
    uint32_t no = 0;
    if (__atomic_load_n(&g_State, __ATOMIC_ACQUIRE) == 0 &&
        __atomic_compare_exchange_n(&g_State, &no, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        const uint32_t rc = nn::fs::MountSdCardForDebug("sd");
        Log("SD card %s (%x), the game's first file is %s", rc ? "NOT mounted" : "mounted", rc, path);
        __atomic_store_n(&g_State, rc ? 3u : 2u, __ATOMIC_RELEASE);
    }
    return nn::fs::OpenFile(out, path, mode);
}

bool Allowed(const char* path) {
    const bool sd = path[0] == 's' && path[1] == 'd' && path[2] == ':';
    const uint32_t state = __atomic_load_n(&g_State, __ATOMIC_ACQUIRE);
    return sd ? state == 2 : state >= 2;
}

}  // namespace

void StartFiles() { ReplaceImport(game::at->slot_OpenFile, OnGameOpensFile); }
bool FilesReady() { return __atomic_load_n(&g_State, __ATOMIC_ACQUIRE) == 2; }

bool ReadWhole(const char* path, void* to, size_t most, size_t& size) {
    size = 0;
    nn::fs::FileHandle file{};
    if (!Allowed(path) || nn::fs::OpenFile(&file, path, nn::fs::kOpenRead)) return false;
    long length = 0;
    bool ok = nn::fs::GetFileSize(&length, file) == 0 && length >= 0;
    if (ok) {
        const size_t n = static_cast<size_t>(length) < most ? static_cast<size_t>(length) : most;
        ok = n == 0 || nn::fs::ReadFile(file, 0, to, n) == 0;
        if (ok) size = n;
    }
    nn::fs::CloseFile(file);
    return ok;
}

bool WriteWhole(const char* path, const void* from, size_t size) {
    if (!Allowed(path)) return false;
    nn::fs::FileHandle file{};
    if (nn::fs::OpenFile(&file, path, nn::fs::kOpenWrite)) {
        if (nn::fs::CreateFile(path, static_cast<long>(size)) || nn::fs::OpenFile(&file, path, nn::fs::kOpenWrite)) return false;
    }
    bool ok = nn::fs::SetFileSize(file, static_cast<long>(size)) == 0;
    if (ok && size) ok = nn::fs::WriteFile(file, 0, from, size, nn::fs::kFlush) == 0;
    if (ok) ok = nn::fs::FlushFile(file) == 0;
    nn::fs::CloseFile(file);
    return ok;
}

void MakeFolder(const char* path) {
    if (Allowed(path)) nn::fs::CreateDirectory(path);          // fails if it is there already: fine
}

bool RemoveFile(const char* path) { return Allowed(path) && nn::fs::DeleteFile(path) == 0; }
bool MoveFile(const char* from, const char* to) { return Allowed(from) && nn::fs::RenameFile(from, to) == 0; }

void ListFiles(const char* folder, void (*each)(void*, const char*), void* context) {
    nn::fs::DirectoryHandle handle{};
    if (!Allowed(folder) || nn::fs::OpenDirectory(&handle, folder, nn::fs::kListFiles)) return;
    static nn::fs::DirectoryEntry s_Entry;             // big, and only one thread lists files at a time
    for (long n = 0; nn::fs::ReadDirectory(&n, &s_Entry, handle, 1) == 0 && n == 1;) {
        s_Entry.name[sizeof(s_Entry.name) - 1] = '\0';
        each(context, s_Entry.name);
    }
    nn::fs::CloseDirectory(handle);
}

}  // namespace base
