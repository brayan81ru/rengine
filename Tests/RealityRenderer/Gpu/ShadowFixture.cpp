#include "ShadowFixture.h"

#include "ShadowFrame.h"

#include "Culling/CullingSettings.h"
#include "Culling/InstanceCulling.h"
#include "Deferred/FrameBuffers.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Meshlets/ClusterCulling.h"
#include "Meshlets/MeshletSettings.h"
#include "Resources/GpuFactory.h"
#include "Resources/SceneResources.h"
#include "ShaderTypes/ShadowConstants.h"
#include "Shadows/CascadedShadowsInputs.h"
#include "Shadows/ShadowDepthPass.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <ShaderLayouts/Test/ShadowTest.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <numbers>

using namespace reality;
using core::AssetId;
using rendercore::RdgAccess;
using rendercore::RdgLoad;
using rendercore::RdgPassKind;

namespace
{

// Of the shader.
struct ShadowTestPoint
{
    glm::vec3 position{0.0f};
    std::uint32_t reserved0 = 0;
    glm::vec3 normal{0.0f};
    std::uint32_t reserved1 = 0;
};

namespace generated = shaderlayout::Test::ShadowTest;
static_assert(generated::ShadowTestPoint::Matches<ShadowTestPoint>());
static_assert(generated::ShadowTestResult::Matches<ShadowFixture::Result>());
static_assert(generated::ShadowConstants::Matches<renderer::ShadowConstants>());

nvrhi::BufferHandle CreateBuffer(rhi::Device& device, std::size_t size, std::size_t stride)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.structStride = static_cast<std::uint32_t>(stride);
    desc.canHaveUAVs = true;
    desc.debugName = "Shadow points";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    return renderer::GpuFactory::CreateBuffer(device, desc);
}

} // namespace

ShadowFixture::ShadowFixture(rhi::Device& usedDevice)
    : SceneFixture(usedDevice)
    , bindingSets(usedDevice)
    , context{usedDevice, pipelines, *tables, samplers, bindingSets}
    , buffers(renderer::FrameBuffers::Create(context))
    , gpuScene(renderer::GpuScene::Create(context))
    , bindings(renderer::SceneBindings::Create(context))
{
    REQUIRE(buffers);
    REQUIRE(gpuScene);
    REQUIRE(bindings);
    instanceCulling = renderer::InstanceCulling::Create(context, *bindings);
    clusterCulling = renderer::ClusterCulling::Create(context, *bindings);
    depthPass = renderer::ShadowDepthPass::Create(context);
    REQUIRE(instanceCulling);
    REQUIRE(clusterCulling);
    REQUIRE(depthPass);
    const std::array<renderer::IMaterialPass*, 1> passes{depthPass.get()};
    materials = std::make_unique<CoreMaterials>(passes);
    REQUIRE(materials->programs);
    resources = renderer::SceneResources::Create(context, materials->registry, *materials->programs, materials->generated);
    shadows = renderer::CascadedShadows::Create(context, *instanceCulling, *clusterCulling, *depthPass);
    REQUIRE(resources);
    REQUIRE(shadows);

    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(false);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pointClamp = samplers.Get(sampler);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Compute;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
        .addItem(nvrhi::BindingLayoutItem::Sampler(2))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(3))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(4))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(5))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(6));
    layout = renderer::GpuFactory::CreateLayout(usedDevice, desc);
    REQUIRE(layout);
    rendercore::ComputePipelineRequest request;
    request.shader = {"Test/ShadowTest", "mainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(layout);
    pipeline = pipelines.Get(pipelines.RequestNow(request));
    REQUIRE(pipeline);
}

ShadowFixture::~ShadowFixture() = default;

renderer::MeshProxy& ShadowFixture::AddStatic(AssetId mesh, AssetId material, const glm::dvec3& position,
                                              const glm::dvec3& scale, const glm::dquat& rotation)
{
    renderer::MeshProxy& proxy = AddInstance(mesh, material, position);
    proxy.world.m_scale = scale;
    proxy.world.m_rotation = rotation;
    proxy.isMovable = false;
    return proxy;
}

renderer::MeshProxy& ShadowFixture::AddGround(AssetId quad, AssetId material, double halfSize,
                                              const glm::dvec3& position)
{
    return AddStatic(quad, material, position, glm::dvec3(halfSize, halfSize, 1.0),
                     glm::angleAxis(-0.5 * std::numbers::pi, glm::dvec3(1.0, 0.0, 0.0)));
}

renderer::DirectionalLightProxy& ShadowFixture::SetSun(const glm::dvec3& toLight)
{
    scene.directionalLights.resize(1);
    renderer::DirectionalLightProxy& light = scene.directionalLights[0];
    light.direction = -glm::vec3(glm::normalize(toLight));
    light.illuminance = 1.0f;
    return light;
}

std::vector<ShadowFixture::Result> ShadowFixture::Evaluate(std::span<const Point> points)
{
    std::vector<ShadowTestPoint> data;
    for (const Point& point : points)
    {
        data.push_back({glm::vec3(point.position - scene.camera->position), 0, point.normal, 0});
    }
    const nvrhi::BufferHandle input = CreateBuffer(device, data.size() * sizeof(ShadowTestPoint), sizeof(ShadowTestPoint));
    const nvrhi::BufferHandle output = CreateBuffer(device, data.size() * sizeof(Result), sizeof(Result));
    REQUIRE(input);
    REQUIRE(output);

    std::vector<std::vector<std::byte>> none;
    RunFrame(
        [&] { ApplyAssets(); },
        [&](rendercore::RenderGraph& frameGraph) {
            const Frame& used = AddScene(frameGraph);
            const auto light = renderer::CascadedShadows::FindLight(scene.directionalLights);
            const renderer::ShadowView view = shadows->AddPasses(
                frameGraph, {scene, relative, *gpuScene, gpuScene->GetStaticCasterChanges(), used.ids,
                        resources->GetMeshes(), *materials->programs, used.culling, used.meshlets, used.isUsingClusters,
                        kReceiverError, light ? &scene.directionalLights[*light] : nullptr});
            REQUIRE(view.IsValid());

            const rendercore::RdgBufferId pointsId = frameGraph.ImportBuffer("Points", *input);
            const rendercore::RdgBufferId resultsId = frameGraph.ImportBuffer("Results", *output);
            frameGraph.AddPass("UploadPoints", RdgPassKind::Copy)
                .Write(pointsId, RdgAccess::CopyWrite, RdgLoad::Discard)
                .Execute([&data, pointsId](const rendercore::RdgPassContext& pass) {
                    pass.GetCommandList().writeBuffer(&pass.GetBuffer(pointsId), data.data(),
                                                      data.size() * sizeof(ShadowTestPoint));
                });
            frameGraph.AddPass("ShadowTest", RdgPassKind::Compute)
                .Read(view.fixedMaps, RdgAccess::NonPixelShaderRead)
                .Read(view.composedMaps, RdgAccess::NonPixelShaderRead)
                .Read(view.ceilings, RdgAccess::NonPixelShaderRead)
                .Read(pointsId, RdgAccess::NonPixelShaderRead)
                .Write(resultsId, RdgAccess::Uav, RdgLoad::Discard)
                .Execute([this, view, pointsId, resultsId, count = data.size()](const rendercore::RdgPassContext& pass) {
                    nvrhi::BindingSetDesc setDesc;
                    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, view.constants))
                        .addItem(nvrhi::BindingSetItem::Texture_SRV(1, &pass.GetTexture(view.fixedMaps)))
                        .addItem(nvrhi::BindingSetItem::Sampler(2, pointClamp))
                        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(3, &pass.GetBuffer(pointsId)))
                        .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(4, &pass.GetBuffer(resultsId)))
                        .addItem(nvrhi::BindingSetItem::Texture_SRV(5, &pass.GetTexture(view.ceilings)))
                        .addItem(nvrhi::BindingSetItem::Texture_SRV(6, &pass.GetTexture(view.composedMaps)));
                    nvrhi::ComputeState state;
                    state.pipeline = pipeline;
                    state.bindings.push_back(bindingSets.Get(setDesc, *layout));
                    pass.GetCommandList().setComputeState(state);
                    pass.GetCommandList().dispatch(static_cast<std::uint32_t>((count + 63) / 64));
                });
        },
        {}, none);

    std::vector<Result> results(data.size());
    ReadBuffer(*output, std::as_writable_bytes(std::span(results)));
    return results;
}

void ShadowFixture::ApplyAssets()
{
    REQUIRE(resources->Apply(scene.assets));
    resources->FinishReplacements();
    if (!scene.assets.loadedMeshes.empty() || !scene.assets.loadedMaterials.empty())
    {
        gpuScene->Invalidate();
    }
    scene.assets.Clear();
}

const ShadowFixture::Frame& ShadowFixture::AddScene(rendercore::RenderGraph& frameGraph)
{
    frame = std::make_unique<Frame>();
    frame->culling = renderer::CullingSettings::FromCVars();
    frame->meshlets = renderer::MeshletSettings::FromCVars(device.GetCaps());
    bindingSets.BeginFrame();
    materials->programs->Update();
    REQUIRE(relative.Build(scene));
    const renderer::MeshTables& meshes = resources->GetMeshes();
    frame->isUsingClusters =
        frame->meshlets.isEnabled && frame->culling.forcedLod < 0 && meshes.GetMaxNodeDepth() != 0;
    gpuScene->Update(scene, relative, *resources, frame->isUsingClusters);
    buffers->AddUploadPass(
        frameGraph, renderer::FrameBuffers::MakeViewConstants(relative.GetCamera(), kNear, scene.camera->extent));
    frame->ids = gpuScene->AddUploadPass(frameGraph);
    REQUIRE(frame->ids.IsValid());
    nvrhi::IBuffer& materialBuffer = *resources->GetMaterials().GetBuffer();
    REQUIRE(bindings->Update(*buffers->GetViewBuffer(), *gpuScene, meshes, materialBuffer));
    REQUIRE(depthPass->Update(*gpuScene, meshes, materialBuffer));
    return *frame;
}

void ShadowFixture::ReadBuffer(nvrhi::IBuffer& buffer, std::span<std::byte> data)
{
    const nvrhi::CommandListHandle copy = device.GetNvrhi().createCommandList();
    rhi::BufferReadback readback(device);
    copy->open();
    REQUIRE(readback.Record(*copy, buffer, nvrhi::BufferRange(0, data.size())));
    copy->close();
    device.GetNvrhi().executeCommandList(copy);
    readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
    REQUIRE(device.WaitIdle());
    REQUIRE(readback.Read(data));
}
