// The global tables of textures and buffers of rhi::BindlessTables. Sets 0 and 1 are reserved for them:
// the regular bindings of a shader that includes this file start at set BINDLESS_FIRST_REGULAR_SET.
#ifndef REALITY_BINDLESS_HLSLI
#define REALITY_BINDLESS_HLSLI

// They must match BindlessTables.h, BindlessTextureIndex.h and BindlessBufferIndex.h.
#define BINDLESS_TEXTURE_SET 0
#define BINDLESS_BUFFER_SET 1
#define BINDLESS_FIRST_REGULAR_SET 2
#define BINDLESS_INVALID_INDEX 0u

// One table seen as several arrays, which is valid because all of them are sampled images. An index must
// be read through the array with the dimension given to BindlessTables::Add.
[[vk::binding(0, BINDLESS_TEXTURE_SET)]] Texture2D<float4> g_BindlessTextures2D[];
[[vk::binding(0, BINDLESS_TEXTURE_SET)]] Texture2DArray<float4> g_BindlessTextures2DArray[];
[[vk::binding(0, BINDLESS_TEXTURE_SET)]] Texture3D<float4> g_BindlessTextures3D[];
[[vk::binding(0, BINDLESS_TEXTURE_SET)]] TextureCube<float4> g_BindlessTexturesCube[];

[[vk::binding(0, BINDLESS_BUFFER_SET)]] ByteAddressBuffer g_BindlessBuffers[];

// Correct for any index, also if it differs between the pixels or threads of a draw or dispatch. If it is
// the same for all of them, such as one from push constants, using the array directly may be faster.
//
// Macros and not functions: this way NonUniformResourceIndex is in the expression that accesses the
// resource, where DXC needs it to decorate the access.
#define BINDLESS_TEXTURE_2D(index) g_BindlessTextures2D[NonUniformResourceIndex(index)]
#define BINDLESS_TEXTURE_2D_ARRAY(index) g_BindlessTextures2DArray[NonUniformResourceIndex(index)]
#define BINDLESS_TEXTURE_3D(index) g_BindlessTextures3D[NonUniformResourceIndex(index)]
#define BINDLESS_TEXTURE_CUBE(index) g_BindlessTexturesCube[NonUniformResourceIndex(index)]
#define BINDLESS_BUFFER(index) g_BindlessBuffers[NonUniformResourceIndex(index)]

#endif // REALITY_BINDLESS_HLSLI
