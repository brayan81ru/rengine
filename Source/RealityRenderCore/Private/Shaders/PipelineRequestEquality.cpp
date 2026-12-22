#include "Shaders/PipelineRequestEquality.h"

#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace reality::rendercore
{

namespace
{

// A change of size in NVRHI means a field to compare here.
static_assert(sizeof(nvrhi::RasterState) == 56);
static_assert(sizeof(nvrhi::DepthStencilState) == 16);
static_assert(sizeof(nvrhi::RenderState) == 144);

bool AreEqual(const nvrhi::RasterState& a, const nvrhi::RasterState& b) noexcept
{
    return a.fillMode == b.fillMode && a.cullMode == b.cullMode &&
           a.frontCounterClockwise == b.frontCounterClockwise && a.depthClipEnable == b.depthClipEnable &&
           a.scissorEnable == b.scissorEnable && a.multisampleEnable == b.multisampleEnable &&
           a.antialiasedLineEnable == b.antialiasedLineEnable && a.depthBias == b.depthBias &&
           a.depthBiasClamp == b.depthBiasClamp && a.slopeScaledDepthBias == b.slopeScaledDepthBias &&
           a.forcedSampleCount == b.forcedSampleCount &&
           a.programmableSamplePositionsEnable == b.programmableSamplePositionsEnable &&
           a.conservativeRasterEnable == b.conservativeRasterEnable && a.quadFillEnable == b.quadFillEnable &&
           std::equal(std::begin(a.samplePositionsX), std::end(a.samplePositionsX), b.samplePositionsX) &&
           std::equal(std::begin(a.samplePositionsY), std::end(a.samplePositionsY), b.samplePositionsY);
}

bool AreEqual(const nvrhi::DepthStencilState::StencilOpDesc& a,
              const nvrhi::DepthStencilState::StencilOpDesc& b) noexcept
{
    return a.failOp == b.failOp && a.depthFailOp == b.depthFailOp && a.passOp == b.passOp &&
           a.stencilFunc == b.stencilFunc;
}

bool AreEqual(const nvrhi::DepthStencilState& a, const nvrhi::DepthStencilState& b) noexcept
{
    return a.depthTestEnable == b.depthTestEnable && a.depthWriteEnable == b.depthWriteEnable &&
           a.depthFunc == b.depthFunc && a.stencilEnable == b.stencilEnable &&
           a.stencilReadMask == b.stencilReadMask && a.stencilWriteMask == b.stencilWriteMask &&
           a.stencilRefValue == b.stencilRefValue && a.dynamicStencilRef == b.dynamicStencilRef &&
           AreEqual(a.frontFaceStencil, b.frontFaceStencil) && AreEqual(a.backFaceStencil, b.backFaceStencil);
}

bool AreEqual(const nvrhi::RenderState& a, const nvrhi::RenderState& b) noexcept
{
    return a.blendState == b.blendState && AreEqual(a.depthStencilState, b.depthStencilState) &&
           AreEqual(a.rasterState, b.rasterState) && a.singlePassStereo == b.singlePassStereo;
}

// The same layout objects, in the same order.
bool AreEqual(const nvrhi::BindingLayoutVector& a, const nvrhi::BindingLayoutVector& b) noexcept
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        if (a[i] != b[i])
        {
            return false;
        }
    }
    return true;
}

} // namespace

bool PipelineRequestEquality::AreEqual(const GraphicsPipelineRequest& a,
                                       const GraphicsPipelineRequest& b) noexcept
{
    return a.vertexShader == b.vertexShader && a.pixelShader == b.pixelShader &&
           a.inputLayout == b.inputLayout && a.primitiveType == b.primitiveType &&
           rendercore::AreEqual(a.renderState, b.renderState) &&
           rendercore::AreEqual(a.bindingLayouts, b.bindingLayouts) && a.framebufferInfo == b.framebufferInfo;
}

bool PipelineRequestEquality::AreEqual(const ComputePipelineRequest& a,
                                       const ComputePipelineRequest& b) noexcept
{
    return a.shader == b.shader && rendercore::AreEqual(a.bindingLayouts, b.bindingLayouts);
}

bool PipelineRequestEquality::AreEqual(const MeshletPipelineRequest& a,
                                       const MeshletPipelineRequest& b) noexcept
{
    return a.amplificationShader == b.amplificationShader && a.meshShader == b.meshShader &&
           a.pixelShader == b.pixelShader && a.primitiveType == b.primitiveType &&
           rendercore::AreEqual(a.renderState, b.renderState) &&
           rendercore::AreEqual(a.bindingLayouts, b.bindingLayouts) && a.framebufferInfo == b.framebufferInfo;
}

} // namespace reality::rendercore
