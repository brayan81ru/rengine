#include "Shaders/PipelineKeyBuilder.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

namespace reality::rendercore
{

namespace
{

// The bytes that are hashed: every value takes 8, in little-endian order.
class KeyBytes
{
public:
    explicit KeyBytes(std::uint64_t kind)
    {
        Add(PipelineKey::kVersion);
        Add(kind);
    }

    template <typename T>
        requires std::is_integral_v<T> || std::is_enum_v<T>
    void Add(T value)
    {
        const auto bits = static_cast<std::uint64_t>(value);
        for (int shift = 0; shift < 64; shift += 8)
        {
            m_bytes.push_back(static_cast<std::byte>((bits >> shift) & 0xff));
        }
    }

    void Add(float value) { Add(std::bit_cast<std::uint32_t>(value == 0.0f ? 0.0f : value)); }

    // hash: 0 for a shader that the request does not have, which then adds nothing else.
    void AddShader(const ShaderKey* key, std::uint64_t hash)
    {
        Add(hash);
        if (key == nullptr)
        {
            return;
        }
        Add(key->stage);
        Add(key->entry.size());
        for (const char character : key->entry)
        {
            Add(static_cast<unsigned char>(character));
        }
    }

    PipelineKey Finish() const { return {core::Fnv1a64::Hash(std::span<const std::byte>(m_bytes))}; }

private:
    std::vector<std::byte> m_bytes{};
};

void Add(KeyBytes& bytes, const nvrhi::BindingLayoutItem& item)
{
    bytes.Add(item.slot);
    bytes.Add(static_cast<std::uint8_t>(item.type));
    bytes.Add(static_cast<std::uint16_t>(item.size));
}

void Add(KeyBytes& bytes, const nvrhi::BindingLayoutVector& layouts)
{
    bytes.Add(layouts.size());
    for (const nvrhi::BindingLayoutHandle& layout : layouts)
    {
        if (const nvrhi::BindingLayoutDesc* const desc = layout->getDesc())
        {
            bytes.Add(0);
            bytes.Add(desc->visibility);
            bytes.Add(desc->registerSpace);
            bytes.Add(desc->registerSpaceIsDescriptorSet);
            bytes.Add(desc->bindingOffsets.shaderResource);
            bytes.Add(desc->bindingOffsets.sampler);
            bytes.Add(desc->bindingOffsets.constantBuffer);
            bytes.Add(desc->bindingOffsets.unorderedAccess);
            bytes.Add(desc->bindings.size());
            for (const nvrhi::BindingLayoutItem& item : desc->bindings)
            {
                Add(bytes, item);
            }
        }
        else
        {
            const nvrhi::BindlessLayoutDesc& bindless = *layout->getBindlessDesc();
            bytes.Add(1);
            bytes.Add(bindless.visibility);
            bytes.Add(bindless.firstSlot);
            bytes.Add(bindless.maxCapacity);
            bytes.Add(bindless.layoutType);
            bytes.Add(bindless.registerSpaces.size());
            for (const nvrhi::BindingLayoutItem& item : bindless.registerSpaces)
            {
                Add(bytes, item);
            }
        }
    }
}

void Add(KeyBytes& bytes, const nvrhi::FramebufferInfo& framebuffer)
{
    bytes.Add(framebuffer.colorFormats.size());
    for (const nvrhi::Format format : framebuffer.colorFormats)
    {
        bytes.Add(format);
    }
    bytes.Add(framebuffer.depthFormat);
    bytes.Add(framebuffer.sampleCount);
    bytes.Add(framebuffer.sampleQuality);
}

void Add(KeyBytes& bytes, const nvrhi::DepthStencilState::StencilOpDesc& stencil)
{
    bytes.Add(stencil.failOp);
    bytes.Add(stencil.depthFailOp);
    bytes.Add(stencil.passOp);
    bytes.Add(stencil.stencilFunc);
}

// targets: how many color targets exist.
void Add(KeyBytes& bytes, const nvrhi::RenderState& state, std::size_t targets)
{
    const nvrhi::BlendState& blend = state.blendState;
    bytes.Add(blend.alphaToCoverageEnable);
    for (std::size_t i = 0; i < targets; ++i)
    {
        const nvrhi::BlendState::RenderTarget& target = blend.targets[i];
        bytes.Add(target.blendEnable);
        bytes.Add(target.srcBlend);
        bytes.Add(target.destBlend);
        bytes.Add(target.blendOp);
        bytes.Add(target.srcBlendAlpha);
        bytes.Add(target.destBlendAlpha);
        bytes.Add(target.blendOpAlpha);
        bytes.Add(target.colorWriteMask);
    }

    const nvrhi::DepthStencilState& depth = state.depthStencilState;
    bytes.Add(depth.depthTestEnable);
    bytes.Add(depth.depthWriteEnable);
    bytes.Add(depth.depthFunc);
    bytes.Add(depth.stencilEnable);
    bytes.Add(depth.stencilReadMask);
    bytes.Add(depth.stencilWriteMask);
    bytes.Add(depth.stencilRefValue);
    bytes.Add(depth.dynamicStencilRef);
    Add(bytes, depth.frontFaceStencil);
    Add(bytes, depth.backFaceStencil);

    const nvrhi::RasterState& raster = state.rasterState;
    bytes.Add(raster.fillMode);
    bytes.Add(raster.cullMode);
    bytes.Add(raster.frontCounterClockwise);
    bytes.Add(raster.depthClipEnable);
    bytes.Add(raster.scissorEnable);
    bytes.Add(raster.multisampleEnable);
    bytes.Add(raster.antialiasedLineEnable);
    bytes.Add(raster.depthBias);
    bytes.Add(raster.depthBiasClamp);
    bytes.Add(raster.slopeScaledDepthBias);
    bytes.Add(raster.forcedSampleCount);
    bytes.Add(raster.programmableSamplePositionsEnable);
    bytes.Add(raster.conservativeRasterEnable);
    bytes.Add(raster.quadFillEnable);
    for (const auto position : raster.samplePositionsX)
    {
        bytes.Add(position);
    }
    for (const auto position : raster.samplePositionsY)
    {
        bytes.Add(position);
    }

    bytes.Add(state.singlePassStereo.enabled);
    bytes.Add(state.singlePassStereo.independentViewportMask);
    bytes.Add(state.singlePassStereo.renderTargetIndexOffset);
}

void Add(KeyBytes& bytes, nvrhi::IInputLayout* layout)
{
    const std::uint32_t count = layout != nullptr ? layout->getNumAttributes() : 0;
    bytes.Add(count);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const nvrhi::VertexAttributeDesc& attribute = *layout->getAttributeDesc(i);
        bytes.Add(attribute.format);
        bytes.Add(attribute.arraySize);
        bytes.Add(attribute.bufferIndex);
        bytes.Add(attribute.offset);
        bytes.Add(attribute.elementStride);
        bytes.Add(attribute.isInstanced);
    }
}

} // namespace

PipelineKey PipelineKeyBuilder::Build(const GraphicsPipelineRequest& request,
                                      std::span<const std::uint64_t> shaderHashes)
{
    REALITY_ASSERT(shaderHashes.size() == 2);
    KeyBytes bytes(0);
    bytes.AddShader(&request.vertexShader, shaderHashes[0]);
    bytes.AddShader(request.pixelShader ? &*request.pixelShader : nullptr, shaderHashes[1]);
    Add(bytes, request.bindingLayouts);
    Add(bytes, request.inputLayout.Get());
    bytes.Add(request.primitiveType);
    Add(bytes, request.framebufferInfo);
    Add(bytes, request.renderState, request.framebufferInfo.colorFormats.size());
    return bytes.Finish();
}

PipelineKey PipelineKeyBuilder::Build(const ComputePipelineRequest& request,
                                      std::span<const std::uint64_t> shaderHashes)
{
    REALITY_ASSERT(shaderHashes.size() == 1);
    KeyBytes bytes(1);
    bytes.AddShader(&request.shader, shaderHashes[0]);
    Add(bytes, request.bindingLayouts);
    return bytes.Finish();
}

PipelineKey PipelineKeyBuilder::Build(const MeshletPipelineRequest& request,
                                      std::span<const std::uint64_t> shaderHashes)
{
    REALITY_ASSERT(shaderHashes.size() == 3);
    KeyBytes bytes(2);
    bytes.AddShader(request.amplificationShader ? &*request.amplificationShader : nullptr, shaderHashes[0]);
    bytes.AddShader(&request.meshShader, shaderHashes[1]);
    bytes.AddShader(request.pixelShader ? &*request.pixelShader : nullptr, shaderHashes[2]);
    Add(bytes, request.bindingLayouts);
    bytes.Add(request.primitiveType);
    Add(bytes, request.framebufferInfo);
    Add(bytes, request.renderState, request.framebufferInfo.colorFormats.size());
    return bytes.Finish();
}

} // namespace reality::rendercore
