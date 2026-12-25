// The PipelineKey of a request: by value, and different for everything that makes another pipeline.
#include "FakeBindingLayout.h"
#include "Shaders/PipelineKeyBuilder.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <set>

using namespace reality::rendercore;

namespace
{

constexpr std::array<std::uint64_t, 2> kHashes{11, 22};

nvrhi::BindingLayoutHandle Layout(std::uint32_t slot)
{
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(slot));
    return nvrhi::BindingLayoutHandle::Create(new FakeBindingLayout(desc));
}

GraphicsPipelineRequest Request()
{
    GraphicsPipelineRequest request;
    request.vertexShader = {"A", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = ShaderKey{"A", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.bindingLayouts.push_back(Layout(0));
    request.framebufferInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
    return request;
}

} // namespace

TEST_CASE("Pipeline key: the same for other objects with the same contents, and another for each change")
{
    const std::uint64_t base = PipelineKeyBuilder::Build(Request(), kHashes).value;
    // Other layout objects, and a path that is not part of it.
    GraphicsPipelineRequest same = Request();
    same.vertexShader.path = "B";
    CHECK(PipelineKeyBuilder::Build(same, kHashes).value == base);
    // Blending of a target that does not exist.
    same.renderState.blendState.targets[1].blendEnable = true;
    CHECK(PipelineKeyBuilder::Build(same, kHashes).value == base);
    // The value of the key is stored in files: it must not change between runs, nor without raising kVersion.
    CHECK(PipelineKeyBuilder::Build(Request(), kHashes).value == base);

    std::set<std::uint64_t> keys{base};
    const auto add = [&keys](const auto& change)
    {
        GraphicsPipelineRequest request = Request();
        change(request);
        CHECK(keys.insert(PipelineKeyBuilder::Build(request, kHashes).value).second);
    };
    using R = GraphicsPipelineRequest;
    add([](R& r) { r.vertexShader.entry = "otherVS"; });
    add([](R& r) { r.bindingLayouts[0] = Layout(1); });
    add([](R& r) { r.primitiveType = nvrhi::PrimitiveType::LineList; });
    add([](R& r) { r.framebufferInfo.setDepthFormat(nvrhi::Format::D32); });
    add([](R& r) { r.framebufferInfo.setSampleCount(4); });
    add([](R& r) { r.renderState.blendState.targets[0].blendEnable = true; });
    add([](R& r) { r.renderState.depthStencilState.stencilRefValue = 1; });
    add([](R& r) { r.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None; });
    add([](R& r) { r.renderState.rasterState.depthBias = 1; });
    add([](R& r) { r.renderState.singlePassStereo.enabled = true; });

    constexpr std::array<std::uint64_t, 2> otherCode{11, 23};
    CHECK(keys.insert(PipelineKeyBuilder::Build(Request(), otherCode).value).second);
}
