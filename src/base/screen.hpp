#pragma once
// Drawing over the finished picture: rectangles cut out of one texture.
#include <cstddef>
#include <cstdint>

namespace base::screen {

struct Vertex { float x, y, z, w, u, v, r, g, b, a; };        // the screen goes from -1 to 1, up is positive
struct Size { int width, height; };                           // of the picture, in pixels

inline constexpr unsigned kTextureWidth = 1024, kTextureHeight = 640;
inline constexpr size_t kScratchSize = 10u << 20;

using ReadyFunction = void (*)();
using FrameFunction = void (*)(Size);

void Start();                                  // any number of times

// Called once, on the drawing thread, before the first picture we draw into.
void OnReady(ReadyFunction f);
// Called for every picture, in the order they were added: the last one draws on top.
void OnFrame(FrameFunction f);

// Only inside a FrameFunction. Three vertices make a triangle; what doesn't fit is left out.
void Draw(const Vertex* vertices, unsigned count);

// The texture: kTextureWidth x kTextureHeight pixels of r, g, b, a. They are copied.
bool SetTexture(const uint8_t* pixels);
// Changes a part of it. A picture on its way to the screen may still show the old one, or half of each.
bool ChangeTexture(unsigned x, unsigned y, unsigned width, unsigned height, const uint8_t* pixels);
bool HasTexture();

// Memory for unpacking files, for use on the drawing thread only.
uint8_t* Scratch();

}  // namespace base::screen
