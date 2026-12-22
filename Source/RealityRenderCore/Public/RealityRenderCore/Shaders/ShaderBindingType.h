#pragma once

#include <cstdint>

namespace reality::rendercore
{

// What SPIR-V tells about a binding. It is less than nvrhi::ResourceType, which is why binding layouts are
// written by hand and then checked: it does not tell structured buffers from raw ones, nor constant buffers
// from volatile ones.
enum class ShaderBindingType : std::uint8_t
{
    ConstantBuffer,       // ConstantBuffer or VolatileConstantBuffer.
    Sampler,              // Sampler.
    Texture,              // Texture_SRV.
    RwTexture,            // Texture_UAV.
    TypedBuffer,          // TypedBuffer_SRV.
    RwTypedBuffer,        // TypedBuffer_UAV.
    Buffer,               // StructuredBuffer_SRV or RawBuffer_SRV.
    RwBuffer,             // StructuredBuffer_UAV or RawBuffer_UAV.
    AccelerationStructure // RayTracingAccelStruct.
};

} // namespace reality::rendercore
