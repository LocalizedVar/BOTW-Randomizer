#pragma once
// The few functions of NVN, the Switch's graphics interface, that drawing takes. They are
// asked for by name; the objects are the driver's own and only reserved here, with room to spare.
#include <cstddef>
#include <cstdint>

namespace base::nvn {

template <size_t kSize> struct alignas(16) Object { uint8_t data[kSize]; };
struct Device; struct CommandBuffer;
struct MemoryPool : Object<0x200> {};
struct MemoryPoolBuilder : Object<0x80> {};
struct Buffer : Object<0x80> {};
struct BufferBuilder : Object<0x80> {};
struct Texture : Object<0x180> {};
struct TextureBuilder : Object<0x100> {};
struct Sampler : Object<0x100> {};
struct SamplerBuilder : Object<0x100> {};
struct TexturePool : Object<0x40> {};
struct SamplerPool : Object<0x40> {};
struct Program : Object<0x180> {};
struct BlendState { uint32_t v[2]; };
struct ColorState { uint32_t v; };
struct ChannelMaskState { uint32_t v; };
struct PolygonState { uint32_t v; };
struct DepthStencilState { uint32_t v[2]; };
struct MultisampleState { uint32_t v[6]; };
struct VertexAttribState { uint32_t v; };
struct VertexStreamState { uint32_t v[2]; };
struct ShaderData { uint64_t code; const void* control; };
struct TextureView;

enum {
    kPoolCpuUncached = 2, kPoolGpuCached = 0x20, kPoolShaderCode = 0x40,
    kTarget2D = 1, kTextureLinear = 0x10, kFormatRg32f = 0x16, kFormatRgba8 = 0x25, kFormatRgba32f = 0x2E,
    kFilterLinear = 1, kTriangles = 4, kAllStages = 0x1f, kStageFragment = 1,
    kBlendOne = 2, kBlendSourceAlpha = 5, kBlendOneMinusSourceAlpha = 6,
};

// name, result, parameters
#define BASE_NVN_FUNCTIONS(F) \
    F(MemoryPoolBuilderSetDevice, void, (MemoryPoolBuilder*, Device*)) \
    F(MemoryPoolBuilderSetDefaults, void, (MemoryPoolBuilder*)) \
    F(MemoryPoolBuilderSetStorage, void, (MemoryPoolBuilder*, void*, size_t)) \
    F(MemoryPoolBuilderSetFlags, void, (MemoryPoolBuilder*, int)) \
    F(MemoryPoolInitialize, uint8_t, (MemoryPool*, const MemoryPoolBuilder*)) \
    F(BufferBuilderSetDevice, void, (BufferBuilder*, Device*)) \
    F(BufferBuilderSetDefaults, void, (BufferBuilder*)) \
    F(BufferBuilderSetStorage, void, (BufferBuilder*, MemoryPool*, ptrdiff_t, size_t)) \
    F(BufferInitialize, uint8_t, (Buffer*, const BufferBuilder*)) \
    F(BufferGetAddress, uint64_t, (const Buffer*)) \
    F(TextureBuilderSetDevice, void, (TextureBuilder*, Device*)) \
    F(TextureBuilderSetDefaults, void, (TextureBuilder*)) \
    F(TextureBuilderSetTarget, void, (TextureBuilder*, int)) \
    F(TextureBuilderSetFlags, void, (TextureBuilder*, int)) \
    F(TextureBuilderSetStride, void, (TextureBuilder*, ptrdiff_t)) \
    F(TextureBuilderSetFormat, void, (TextureBuilder*, int)) \
    F(TextureBuilderSetSize2D, void, (TextureBuilder*, int, int)) \
    F(TextureBuilderSetStorage, void, (TextureBuilder*, MemoryPool*, ptrdiff_t)) \
    F(TextureBuilderGetStorageSize, size_t, (const TextureBuilder*)) \
    F(TextureInitialize, uint8_t, (Texture*, const TextureBuilder*)) \
    F(SamplerBuilderSetDevice, void, (SamplerBuilder*, Device*)) \
    F(SamplerBuilderSetDefaults, void, (SamplerBuilder*)) \
    F(SamplerBuilderSetMinMagFilter, void, (SamplerBuilder*, int, int)) \
    F(SamplerInitialize, uint8_t, (Sampler*, const SamplerBuilder*)) \
    F(TexturePoolInitialize, uint8_t, (TexturePool*, const MemoryPool*, ptrdiff_t, int)) \
    F(TexturePoolRegisterTexture, void, (const TexturePool*, int, const Texture*, const TextureView*)) \
    F(SamplerPoolInitialize, uint8_t, (SamplerPool*, const MemoryPool*, ptrdiff_t, int)) \
    F(SamplerPoolRegisterSampler, void, (const SamplerPool*, int, const Sampler*)) \
    F(DeviceGetTextureHandle, uint64_t, (const Device*, int, int)) \
    F(ProgramInitialize, uint8_t, (Program*, Device*)) \
    F(ProgramSetShaders, uint8_t, (Program*, int, const ShaderData*)) \
    F(BlendStateSetDefaults, void, (BlendState*)) \
    F(BlendStateSetBlendFunc, void, (BlendState*, int, int, int, int)) \
    F(ColorStateSetDefaults, void, (ColorState*)) \
    F(ColorStateSetBlendEnable, void, (ColorState*, int, uint8_t)) \
    F(ChannelMaskStateSetDefaults, void, (ChannelMaskState*)) \
    F(PolygonStateSetDefaults, void, (PolygonState*)) \
    F(PolygonStateSetCullFace, void, (PolygonState*, int)) \
    F(DepthStencilStateSetDefaults, void, (DepthStencilState*)) \
    F(DepthStencilStateSetDepthTestEnable, void, (DepthStencilState*, uint8_t)) \
    F(DepthStencilStateSetDepthWriteEnable, void, (DepthStencilState*, uint8_t)) \
    F(MultisampleStateSetDefaults, void, (MultisampleState*)) \
    F(VertexAttribStateSetDefaults, void, (VertexAttribState*)) \
    F(VertexAttribStateSetFormat, void, (VertexAttribState*, int, ptrdiff_t)) \
    F(VertexAttribStateSetStreamIndex, void, (VertexAttribState*, int)) \
    F(VertexStreamStateSetDefaults, void, (VertexStreamState*)) \
    F(VertexStreamStateSetStride, void, (VertexStreamState*, ptrdiff_t)) \
    F(CommandBufferSetRenderTargets, void, (CommandBuffer*, int, const Texture* const*, const TextureView* const*, const Texture*, const TextureView*)) \
    F(CommandBufferSetViewport, void, (CommandBuffer*, int, int, int, int)) \
    F(CommandBufferSetScissor, void, (CommandBuffer*, int, int, int, int)) \
    F(CommandBufferBindBlendState, void, (CommandBuffer*, const BlendState*)) \
    F(CommandBufferBindColorState, void, (CommandBuffer*, const ColorState*)) \
    F(CommandBufferBindChannelMaskState, void, (CommandBuffer*, const ChannelMaskState*)) \
    F(CommandBufferBindPolygonState, void, (CommandBuffer*, const PolygonState*)) \
    F(CommandBufferBindDepthStencilState, void, (CommandBuffer*, const DepthStencilState*)) \
    F(CommandBufferBindMultisampleState, void, (CommandBuffer*, const MultisampleState*)) \
    F(CommandBufferBindVertexAttribState, void, (CommandBuffer*, int, const VertexAttribState*)) \
    F(CommandBufferBindVertexStreamState, void, (CommandBuffer*, int, const VertexStreamState*)) \
    F(CommandBufferBindProgram, void, (CommandBuffer*, const Program*, int)) \
    F(CommandBufferBindVertexBuffer, void, (CommandBuffer*, int, uint64_t, size_t)) \
    F(CommandBufferBindTexture, void, (CommandBuffer*, int, int, uint64_t)) \
    F(CommandBufferSetTexturePool, void, (CommandBuffer*, const TexturePool*)) \
    F(CommandBufferSetSamplerPool, void, (CommandBuffer*, const SamplerPool*)) \
    F(CommandBufferDrawArrays, void, (CommandBuffer*, int, int, int))

#define BASE_NVN_POINTER(name, result, parameters) inline result (*name) parameters = nullptr;
BASE_NVN_FUNCTIONS(BASE_NVN_POINTER)
#undef BASE_NVN_POINTER

}  // namespace base::nvn
