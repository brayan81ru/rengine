#include "LocalShadowFixture.h"

#include "GpuScene/GpuScene.h"
#include "Resources/GpuFactory.h"
#include "Resources/SceneResources.h"
#include "ShaderTypes/ShadowConstants.h"
#include "ShadowFrame.h"
#include "Shadows/CascadedShadowsInputs.h"
#include "Shadows/LocalShadowsInputs.h"

#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <ShaderLayouts/Test/LocalShadowTest.h>

#include <doctest/doctest.h>

#include <algorithm>

using namespace reality;
using rendercore::RdgAccess;
using rendercore::RdgLoad;
using rendercore::RdgPassKind;

namespace
{

// Of the shader.
struct LocalShadowTestPoint
{
    glm::vec3 position{0.0f};
    std::uint32_t shadow = 0;
    glm::vec3 normal{0.0f};
    std::uint32_t reserved0 = 0;
};

namespace generated = shaderlayout::Test::LocalShadowTest;
static_assert(generated::LocalShadowTestPoint::Matches<LocalShadowTestPoint>());
static_assert(generated::LocalShadowTestResult::Matches<LocalShadowFixture::LocalResult>());

nvrhi::BufferHandle CreateBuffer(rhi::Device& device, std::size_t size, std::size_t stride)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.structStride = static_cast<std::uint32_t>(stride);
    desc.canHaveUAVs = true;
    desc.debugName = "Local shadow points";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    return renderer::GpuFactory::CreateBuffer(device, desc);
}

} // namespace

LocalShadowFixture::LocalShadowFixture(rhi::Device& usedDevice)
    : ShadowFixture(usedDevice)
    , localShadows(renderer::LocalShadows::Create(context, *instanceCulling, *clusterCulling, *depthPass))
{
    REQUIRE(localShadows);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Compute;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(3))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(4))
        .addItem(nvrhi::BindingLayoutItem::Sampler(5))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(6))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(7));
    localLayout = renderer::GpuFactory::CreateLayout(usedDevice, desc);
    REQUIRE(localLayout);
    rendercore::ComputePipelineRequest request;
    request.shader = {"Test/LocalShadowTest", "mainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(localLayout);
    localPipeline = pipelines.Get(pipelines.RequestNow(request));
    REQUIRE(localPipeline);
}

LocalShadowFixture::~LocalShadowFixture() = default;

renderer::PunctualLightProxy& LocalShadowFixture::AddPoint(const glm::dvec3& position, float range, float sourceRadius)
{
    renderer::PunctualLightProxy& light = scene.punctualLights.emplace_back();
    light.position = position;
    light.range = range;
    light.sourceRadius = sourceRadius;
    light.intensity = 1.0f;
    light.isMovable = false;
    light.objectId = nextLightId++;
    return light;
}

renderer::PunctualLightProxy& LocalShadowFixture::AddSpot(const glm::dvec3& position, const glm::dvec3& direction,
                                                          float range, double halfAngleDegrees, float sourceRadius)
{
    renderer::PunctualLightProxy& light = AddPoint(position, range, sourceRadius);
    light.type = renderer::PunctualLightType::Spot;
    light.direction = glm::vec3(glm::normalize(direction));
    light.outerAngle = static_cast<float>(glm::radians(halfAngleDegrees));
    return light;
}

std::vector<LocalShadowFixture::LocalResult> LocalShadowFixture::EvaluateLocal(std::span<const LocalPoint> points)
{
    const nvrhi::BufferHandle input =
        CreateBuffer(device, points.size() * sizeof(LocalShadowTestPoint), sizeof(LocalShadowTestPoint));
    const nvrhi::BufferHandle output = CreateBuffer(device, points.size() * sizeof(LocalResult), sizeof(LocalResult));
    REQUIRE(input);
    REQUIRE(output);
    std::vector<LocalShadowTestPoint> data;
    std::vector<std::vector<std::byte>> none;
    RunFrame(
        [&] { ApplyAssets(); },
        [&](rendercore::RenderGraph& frameGraph) {
            const Frame& used = AddScene(frameGraph);
            const renderer::ShadowView sun = shadows->AddPasses(
                frameGraph, {scene, relative, *gpuScene, gpuScene->GetStaticCasterChanges(), used.ids,
                        resources->GetMeshes(), *materials->programs, used.culling, used.meshlets, used.isUsingClusters,
                        kReceiverError, nullptr});
            const renderer::LocalShadowView view = localShadows->AddPasses(
                frameGraph, {scene, relative, *gpuScene, gpuScene->GetStaticCasterChanges(), used.ids,
                        resources->GetMeshes(), *materials->programs, used.culling, used.meshlets, used.isUsingClusters,
                        kFocalPixels, true});
            REQUIRE(view.IsValid());
            for (const LocalPoint& point : points)
            {
                data.push_back({glm::vec3(point.position - scene.camera->position), view.shadowOfLight[point.light],
                                point.normal, 0});
            }

            const rendercore::RdgBufferId pointsId = frameGraph.ImportBuffer("Points", *input);
            const rendercore::RdgBufferId resultsId = frameGraph.ImportBuffer("Results", *output);
            frameGraph.AddPass("UploadPoints", RdgPassKind::Copy)
                .Write(pointsId, RdgAccess::CopyWrite, RdgLoad::Discard)
                .Execute([&data, pointsId](const rendercore::RdgPassContext& pass) {
                    pass.GetCommandList().writeBuffer(&pass.GetBuffer(pointsId), data.data(),
                                                      data.size() * sizeof(LocalShadowTestPoint));
                });
            frameGraph.AddPass("LocalShadowTest", RdgPassKind::Compute)
                .Read(view.atlas, RdgAccess::NonPixelShaderRead)
                .Read(view.ceilings, RdgAccess::NonPixelShaderRead)
                .Read(view.lights, RdgAccess::NonPixelShaderRead)
                .Read(view.faces, RdgAccess::NonPixelShaderRead)
                .Read(pointsId, RdgAccess::NonPixelShaderRead)
                .Write(resultsId, RdgAccess::Uav, RdgLoad::Discard)
                .Execute([this, constants = sun.constants, view, pointsId, resultsId,
                          count = points.size()](const rendercore::RdgPassContext& pass) {
                    nvrhi::BindingSetDesc setDesc;
                    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, constants))
                        .addItem(nvrhi::BindingSetItem::Texture_SRV(1, &pass.GetTexture(view.atlas)))
                        .addItem(nvrhi::BindingSetItem::Texture_SRV(2, &pass.GetTexture(view.ceilings)))
                        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(3, &pass.GetBuffer(view.lights)))
                        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(4, &pass.GetBuffer(view.faces)))
                        .addItem(nvrhi::BindingSetItem::Sampler(5, pointClamp))
                        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(6, &pass.GetBuffer(pointsId)))
                        .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(7, &pass.GetBuffer(resultsId)));
                    nvrhi::ComputeState state;
                    state.pipeline = localPipeline;
                    state.bindings.push_back(bindingSets.Get(setDesc, *localLayout));
                    pass.GetCommandList().setComputeState(state);
                    pass.GetCommandList().dispatch(static_cast<std::uint32_t>((count + 63) / 64));
                });
        },
        {}, none);
    std::vector<LocalResult> results(points.size());
    ReadBuffer(*output, std::as_writable_bytes(std::span(results)));
    return results;
}
