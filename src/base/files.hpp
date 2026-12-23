#pragma once
// Files on the SD card and of the game.
//
// nn::fs is the game's SDK (module "sdk"); the loader finds these by name. It ends
// the program for a path without a known mount name, and works only once the game
// has set it up: from the game's first own OpenFile on. FilesReady() says so.
#include <cstddef>
#include <cstdint>

namespace nn::fs {

struct FileHandle { void* file; };
struct WriteOption { int flags; };
enum { kOpenRead = 1, kOpenWrite = 2 };        // for OpenFile
inline constexpr WriteOption kFlush{1};

uint32_t OpenFile(FileHandle* out, const char* path, int mode);
void CloseFile(FileHandle file);
uint32_t CreateFile(const char* path, long size);
uint32_t CreateDirectory(const char* path);
uint32_t GetFileSize(long* out, FileHandle file);
uint32_t SetFileSize(FileHandle file, long size);
uint32_t ReadFile(FileHandle file, long at, void* to, unsigned long size);
uint32_t WriteFile(FileHandle file, long at, const void* from, unsigned long size, const WriteOption& option);
uint32_t FlushFile(FileHandle file);
uint32_t MountSdCardForDebug(const char* name);

}  // namespace nn::fs

namespace base {

void StartFiles();                             // before the game's main function
bool FilesReady();                             // nn::fs works and "sd:" is there

// The whole file, or its first `most` bytes. False if there is none.
bool ReadWhole(const char* path, void* to, size_t most, size_t& size);
// Creates or replaces the file.
bool WriteWhole(const char* path, const void* from, size_t size);
void MakeFolder(const char* path);

}  // namespace base
