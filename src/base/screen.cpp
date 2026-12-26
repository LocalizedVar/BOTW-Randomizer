// The game records each picture into one main command buffer, inside
// sead::GameFrameworkNx::procDraw_. The last thing that function does with it is to end
// the recording, so our drawing goes in right before that.
#include "screen.hpp"
#include "../game/addresses.hpp"
#include "game_module.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "nvn.hpp"
#include "shader_data.hpp"
#include "system.hpp"

extern "C" void* nvnBootstrapLoader(const char* name);

namespace base::screen {
namespace {

using namespace nvn;

// ---- what the game has ----------------------------------------------------

struct Graphics {                                              // sead::GraphicsNvn
    uint8_t start;
    Device* device() { return *reinterpret_cast<Device**>(&start + game::in->graphics.device); }
    uint8_t* display() { return *reinterpret_cast<uint8_t**>(&start + game::in->graphics.display); }
    TexturePool* textures() { return reinterpret_cast<TexturePool*>(&start + game::in->graphics.texturePool); }
    SamplerPool* samplers() { return reinterpret_cast<SamplerPool*>(&start + game::in->graphics.samplerPool); }
};
Graphics* TheGraphics() {
    Graphics** const at = game::Has(game::in->instances.direct) ? &Variable<Graphics*>(game::at->slot_GraphicsNvn) : Variable<Graphics**>(game::at->slot_GraphicsNvn);
    return at ? *at : nullptr;
}

// The display buffer: the textures shown in turn, and which one is next.
bool Target(const uint8_t* display, const Texture*& texture, Size& size) {
    const int32_t index = *reinterpret_cast<const int32_t*>(display + game::in->display.index);
    const uint8_t count = display[game::in->display.count];
    if (index < 0 || index >= count || count > 4) return false;
    texture = reinterpret_cast<const Texture* const*>(display + game::in->display.textures)[index];
    size = {static_cast<int>(*reinterpret_cast<const float*>(display + game::in->display.size)), static_cast<int>(*reinterpret_cast<const float*>(display + game::in->display.size + 4))};
    return texture && size.width > 0 && size.height > 0;
}

// ---- memory ---------------------------------------------------------------

constexpr size_t kPage = 0x1000;
constexpr unsigned kTurns = 4;                                 // pictures that may still be on their way to the screen
constexpr size_t kTurnSize = 1u << 20;                         // 4,369 rectangles each
constexpr size_t kPixels = kTextureWidth * kTextureHeight * 4;
constexpr int kDescriptors = 256 + 8, kOurs = 256;             // the first 256 of a pool are the driver's

alignas(kPage) uint8_t g_Vertices[kTurns * kTurnSize];
// The texture lies in plain rows, written by us. (Copied by a command into the driver's own
// arrangement, it got lost while the game starts: the first 15 pictures' copies never arrived.)
alignas(kPage) uint8_t g_TextureMemory[kPixels];
alignas(kPage) uint8_t g_PoolMemory[2 * 4 * kPage];
alignas(kPage) uint8_t g_CodeMemory[2 * kPage];                // the driver wants 1 KB of it left free
alignas(kPage) uint8_t g_Scratch[kScratchSize];

MemoryPool g_VertexPool, g_TexturePool, g_DescriptorPool, g_CodePool;
Buffer g_VertexBuffer, g_CodeBuffer;
Texture g_Texture;
Sampler g_Sampler;
TexturePool g_Textures;
SamplerPool g_Samplers;
Program g_Program;
BlendState g_Blend;
ColorState g_Color;
ChannelMaskState g_Channels;
PolygonState g_Polygon;
DepthStencilState g_Depth;
MultisampleState g_Multisample;
VertexAttribState g_Attributes[3];
VertexStreamState g_Stream;
uint64_t g_TextureHandle = 0;

// ---- state ----------------------------------------------------------------

constexpr unsigned kMaxFunctions = 8;
FrameFunction g_Frame[kMaxFunctions];
ReadyFunction g_Ready[kMaxFunctions];
unsigned g_FrameCount = 0, g_ReadyCount = 0;

enum class Stage { New, Works, Broken };
Stage g_Stage = Stage::New;
bool g_HasTexture = false;
CommandBuffer* g_Commands = nullptr;                           // only while a picture is being drawn
unsigned g_Turn = 0;
size_t g_Used = 0;

base::Hook<void(uint8_t*)> g_ProcDraw;
using EndRecording = uint64_t (*)(CommandBuffer*);
EndRecording g_EndRecording = nullptr;
CommandBuffer* g_Main = nullptr;                               // set while the game draws a picture

// ---- setting up -----------------------------------------------------------

bool MakePool(Device* device, MemoryPool& pool, void* memory, size_t size, int flags) {
    MemoryPoolBuilder b;
    MemoryPoolBuilderSetDevice(&b, device);
    MemoryPoolBuilderSetDefaults(&b);
    MemoryPoolBuilderSetStorage(&b, memory, size);
    MemoryPoolBuilderSetFlags(&b, flags);
    return MemoryPoolInitialize(&pool, &b);
}
bool MakeBuffer(Device* device, Buffer& buffer, MemoryPool& pool, size_t size) {
    BufferBuilder b;
    BufferBuilderSetDevice(&b, device);
    BufferBuilderSetDefaults(&b);
    BufferBuilderSetStorage(&b, &pool, 0, size);
    return BufferInitialize(&buffer, &b);
}

const char* FindFunctions(Device* device) {
    using GetFunction = void* (*)(const Device*, const char*);
    const auto get = reinterpret_cast<GetFunction>(nvnBootstrapLoader("nvnDeviceGetProcAddress"));
    if (!get) return "nvnDeviceGetProcAddress";
#define BASE_NVN_FIND(name, result, parameters) \
    name = reinterpret_cast<result (*) parameters>(get(device, "nvn" #name)); \
    if (!name) return #name;
    BASE_NVN_FUNCTIONS(BASE_NVN_FIND)
#undef BASE_NVN_FIND
    return nullptr;
}

// Returns what went wrong, or null.
const char* SetUp(Device* device) {
    if (const char* missing = FindFunctions(device)) return missing;

    constexpr size_t kFragmentAt = 0x400;
    static_assert(sizeof(shader::kVertexCode) <= kFragmentAt && kFragmentAt + sizeof(shader::kFragmentCode) + 1024 <= sizeof(g_CodeMemory));
    __builtin_memcpy(g_CodeMemory, shader::kVertexCode, sizeof(shader::kVertexCode));
    __builtin_memcpy(g_CodeMemory + kFragmentAt, shader::kFragmentCode, sizeof(shader::kFragmentCode));

    if (!MakePool(device, g_VertexPool, g_Vertices, sizeof(g_Vertices), kPoolCpuUncached | kPoolGpuCached) ||
        !MakePool(device, g_TexturePool, g_TextureMemory, sizeof(g_TextureMemory), kPoolCpuUncached | kPoolGpuCached) ||
        !MakePool(device, g_DescriptorPool, g_PoolMemory, sizeof(g_PoolMemory), kPoolCpuUncached | kPoolGpuCached) ||
        !MakePool(device, g_CodePool, g_CodeMemory, sizeof(g_CodeMemory), kPoolCpuUncached | kPoolGpuCached | kPoolShaderCode)) return "a memory pool";
    if (!MakeBuffer(device, g_VertexBuffer, g_VertexPool, sizeof(g_Vertices)) ||
        !MakeBuffer(device, g_CodeBuffer, g_CodePool, sizeof(g_CodeMemory))) return "a buffer";

    TextureBuilder t;
    TextureBuilderSetDevice(&t, device);
    TextureBuilderSetDefaults(&t);
    TextureBuilderSetTarget(&t, kTarget2D);
    TextureBuilderSetFormat(&t, kFormatRgba8);
    TextureBuilderSetFlags(&t, kTextureLinear);
    TextureBuilderSetSize2D(&t, kTextureWidth, kTextureHeight);
    TextureBuilderSetStride(&t, kTextureWidth * 4);
    if (TextureBuilderGetStorageSize(&t) != sizeof(g_TextureMemory)) return "the texture's size";
    TextureBuilderSetStorage(&t, &g_TexturePool, 0);
    if (!TextureInitialize(&g_Texture, &t)) return "the texture";

    SamplerBuilder s;
    SamplerBuilderSetDevice(&s, device);
    SamplerBuilderSetDefaults(&s);
    SamplerBuilderSetMinMagFilter(&s, kFilterLinear, kFilterLinear);
    if (!SamplerInitialize(&g_Sampler, &s)) return "the sampler";
    if (!TexturePoolInitialize(&g_Textures, &g_DescriptorPool, 0, kDescriptors) ||
        !SamplerPoolInitialize(&g_Samplers, &g_DescriptorPool, sizeof(g_PoolMemory) / 2, kDescriptors)) return "a descriptor pool";
    TexturePoolRegisterTexture(&g_Textures, kOurs, &g_Texture, nullptr);
    SamplerPoolRegisterSampler(&g_Samplers, kOurs, &g_Sampler);
    g_TextureHandle = DeviceGetTextureHandle(device, kOurs, kOurs);

    const uint64_t code = BufferGetAddress(&g_CodeBuffer);
    const ShaderData shaders[2] = {{code, shader::kVertexControl}, {code + kFragmentAt, shader::kFragmentControl}};
    if (!ProgramInitialize(&g_Program, device) || !ProgramSetShaders(&g_Program, 2, shaders)) return "the shaders";

    BlendStateSetDefaults(&g_Blend);
    BlendStateSetBlendFunc(&g_Blend, kBlendSourceAlpha, kBlendOneMinusSourceAlpha, kBlendOne, kBlendOneMinusSourceAlpha);
    ColorStateSetDefaults(&g_Color);
    ColorStateSetBlendEnable(&g_Color, 0, 1);
    ChannelMaskStateSetDefaults(&g_Channels);
    PolygonStateSetDefaults(&g_Polygon);
    PolygonStateSetCullFace(&g_Polygon, 0);
    DepthStencilStateSetDefaults(&g_Depth);
    DepthStencilStateSetDepthTestEnable(&g_Depth, 0);
    DepthStencilStateSetDepthWriteEnable(&g_Depth, 0);
    MultisampleStateSetDefaults(&g_Multisample);
    constexpr struct { int format; ptrdiff_t at; } kAttributes[3] = {
        {kFormatRgba32f, offsetof(Vertex, x)}, {kFormatRg32f, offsetof(Vertex, u)}, {kFormatRgba32f, offsetof(Vertex, r)}};
    for (unsigned i = 0; i < 3; ++i) {
        VertexAttribStateSetDefaults(&g_Attributes[i]);
        VertexAttribStateSetFormat(&g_Attributes[i], kAttributes[i].format, kAttributes[i].at);
        VertexAttribStateSetStreamIndex(&g_Attributes[i], 0);
    }
    VertexStreamStateSetDefaults(&g_Stream);
    VertexStreamStateSetStride(&g_Stream, sizeof(Vertex));
    return nullptr;
}

// ---- one picture ----------------------------------------------------------

void DrawPicture(CommandBuffer* commands) {
    Graphics* const graphics = TheGraphics();
    if (!graphics || !graphics->device() || !graphics->display() || g_Stage == Stage::Broken) return;
    if (g_Stage == Stage::New) {
        const char* wrong = SetUp(graphics->device());
        g_Stage = wrong ? Stage::Broken : Stage::Works;
        Log("drawing %s%s", wrong ? "can't be set up: " : "is ready", wrong ? wrong : "");
        if (wrong) return;
        for (unsigned i = 0; i < g_ReadyCount; ++i) g_Ready[i]();
    }
    const Texture* target = nullptr;
    Size size{};
    if (!Target(graphics->display(), target, size)) return;

    CommandBufferSetRenderTargets(commands, 1, &target, nullptr, nullptr, nullptr);
    CommandBufferSetViewport(commands, 0, 0, size.width, size.height);
    CommandBufferSetScissor(commands, 0, 0, size.width, size.height);
    CommandBufferBindBlendState(commands, &g_Blend);
    CommandBufferBindColorState(commands, &g_Color);
    CommandBufferBindChannelMaskState(commands, &g_Channels);
    CommandBufferBindPolygonState(commands, &g_Polygon);
    CommandBufferBindDepthStencilState(commands, &g_Depth);
    CommandBufferBindMultisampleState(commands, &g_Multisample);
    CommandBufferBindVertexAttribState(commands, 3, g_Attributes);
    CommandBufferBindVertexStreamState(commands, 1, &g_Stream);
    CommandBufferBindProgram(commands, &g_Program, kAllStages);
    CommandBufferSetTexturePool(commands, &g_Textures);
    CommandBufferSetSamplerPool(commands, &g_Samplers);
    CommandBufferBindTexture(commands, kStageFragment, 0, g_TextureHandle);

    g_Turn = (g_Turn + 1) % kTurns;
    g_Used = 0;
    g_Commands = commands;
    for (unsigned i = 0; i < g_FrameCount; ++i) g_Frame[i](size);
    g_Commands = nullptr;

    CommandBufferSetTexturePool(commands, graphics->textures());
    CommandBufferSetSamplerPool(commands, graphics->samplers());
}

uint64_t OnEndRecording(CommandBuffer* commands) {
    if (commands == g_Main) { g_Main = nullptr; DrawPicture(commands); }
    return g_EndRecording(commands);
}

void OnProcDraw(uint8_t* framework) {
    if (!g_EndRecording) {                                     // the game has asked for its functions by now
        EndRecording& used = *Variable<EndRecording*>(game::at->slot_nvnCommandBufferEndRecording);
        g_EndRecording = used;
        used = OnEndRecording;
    }
    g_Main = *reinterpret_cast<CommandBuffer**>(framework + game::in->graphics.commands);
    g_ProcDraw.original(framework);
    g_Main = nullptr;
}

}  // namespace

void Start() {
    static bool s_Done = false;
    if (s_Done) return;
    s_Done = true;
    g_ProcDraw.Set(game::at->GameFrameworkNx_procDraw, OnProcDraw);
}

void OnReady(ReadyFunction f) { if (g_ReadyCount < kMaxFunctions) g_Ready[g_ReadyCount++] = f; else Log("OnReady: no room"); }
void OnFrame(FrameFunction f) { if (g_FrameCount < kMaxFunctions) g_Frame[g_FrameCount++] = f; else Log("OnFrame: no room"); }

void Draw(const Vertex* vertices, unsigned count) {
    if (!g_Commands) return;
    const unsigned room = static_cast<unsigned>((kTurnSize - g_Used) / sizeof(Vertex));
    if (count > room) count = room;
    count -= count % 3;
    if (!count) return;
    const size_t at = g_Turn * kTurnSize + g_Used, size = count * sizeof(Vertex);
    __builtin_memcpy(g_Vertices + at, vertices, size);
    CommandBufferBindVertexBuffer(g_Commands, 0, BufferGetAddress(&g_VertexBuffer) + at, size);
    CommandBufferDrawArrays(g_Commands, kTriangles, 0, static_cast<int>(count));
    g_Used += size;
}

bool SetTexture(const uint8_t* pixels) {
    if (g_Stage == Stage::Broken) return false;
    __builtin_memcpy(g_TextureMemory, pixels, sizeof(g_TextureMemory));
    g_HasTexture = true;
    return true;
}
bool ChangeTexture(unsigned x, unsigned y, unsigned width, unsigned height, const uint8_t* pixels) {
    if (!g_HasTexture || x + width > kTextureWidth || y + height > kTextureHeight) return false;
    for (unsigned row = 0; row < height; ++row)
        __builtin_memcpy(g_TextureMemory + ((y + row) * kTextureWidth + x) * 4, pixels + row * width * 4, width * 4);
    return true;
}
bool HasTexture() { return g_HasTexture; }

uint8_t* Scratch() { return g_Scratch; }

}  // namespace base::screen
