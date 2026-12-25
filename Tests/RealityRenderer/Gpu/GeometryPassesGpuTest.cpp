// The geometry passes on their own, to read the textures of the G-buffer.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "SceneFixture.h"

#include "CoreMaterials.h"
#include "Culling/CpuCulling.h"
#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Deferred/DebugViewPass.h"
#include "Deferred/DeferredGeometry.h"
#include "Deferred/FrameBuffers.h"
#include "Deferred/GBuffer.h"
#include "Deferred/SceneDrawLists.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/SceneBindings.h"
#include "Material/IMaterialPass.h"
#include "RendererContext.h"
#include "Resources/SceneResources.h"

#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>
#include <RealityRenderer/Scene/RelativeScene.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cstring>
#include <span>

using namespace reality;
using core::AssetId;
using rendercore::RdgAccess;
using rendercore::RdgLoad;

namespace
{

constexpr std::uint32_t kSize = 512;
constexpr std::uint16_t kHalfOne = 0x3C00;

template <class T>
T ReadAt(const std::vector<std::byte>& bytes, std::size_t offset)
{
    T value{};
    REQUIRE(offset + sizeof(value) <= bytes.size());
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

} // namespace

TEST_CASE("Geometry passes: every pixel with depth has its G-buffer, and no other")
{
    RunValidated([](rhi::Device& device) {
        SceneFixture f(device, kSize);
        rendercore::BindingSetCache bindingSets(device);
        const renderer::RendererContext context{device, f.pipelines, *f.tables, f.samplers, bindingSets};
        const auto buffers = renderer::FrameBuffers::Create(context);
        const auto gpuScene = renderer::GpuScene::Create(context);
        const auto bindings = renderer::SceneBindings::Create(context);
        const auto culling = renderer::CpuCulling::Create(context);
        REQUIRE(buffers);
        REQUIRE(gpuScene);
        REQUIRE(bindings);
        REQUIRE(culling);
        const auto passes = renderer::DeferredGeometry::Create(context, *bindings);
        const auto depthView = renderer::DebugViewPass::Create(context, nvrhi::Format::R32_FLOAT);
        REQUIRE(passes);
        const std::array<renderer::IMaterialPass*, 1> materialPasses{passes.get()};
        CoreMaterials coreMaterials(materialPasses);
        REQUIRE(coreMaterials.programs);
        const auto resources =
            renderer::SceneResources::Create(context, coreMaterials.registry, *coreMaterials.programs, coreMaterials.generated);
        REQUIRE(resources);
        REQUIRE(depthView);
        REQUIRE(depthView->Prepare());

        // Many small triangles, with 16-bit and 32-bit indices, that cross each other in every variant.
        std::vector<std::array<std::uint8_t, 4>> texels;
        for (std::uint32_t i = 0; i < 16 * 16; ++i)
        {
            texels.push_back({255, 255, 255, static_cast<std::uint8_t>((i * 89) % 256)});
        }
        const AssetId alpha = f.AddTexture("Alpha", 16, 16, texels);
        std::vector<AssetId> materials;
        for (const auto mode : {core::MaterialBlendMode::Opaque, core::MaterialBlendMode::Masked})
        {
            for (const bool isTwoSided : {false, true})
            {
                MaterialBuilder builder;
                builder.Blend(mode).Texture("BaseColorTexture", alpha, core::MaterialFilter::Linear);
                if (isTwoSided)
                {
                    builder.TwoSided();
                }
                materials.push_back(f.AddMaterial("Material" + std::to_string(materials.size()), builder));
            }
        }
        const AssetId small = f.AddMesh("Small", MeshSource::Waves(200));
        const AssetId large = f.AddMesh("Large", MeshSource::Waves(280));
        for (int i = 0; i < 16; ++i)
        {
            renderer::MeshProxy& proxy = f.AddInstance(i % 2 == 0 ? small : large, materials[std::size_t(i / 2 % 4)],
                                                       {0.37 * (i % 4) - 0.6, 0.31 * (i / 4) - 0.5, -1.7 - 0.07 * i});
            proxy.world.m_rotation =
                glm::angleAxis(0.9 * i, glm::normalize(glm::dvec3(1.0, 0.3 * i - 2.0, 0.17 * i)));
            proxy.world.m_scale = glm::dvec3(i % 8 < 4 ? 0.9 : -0.9, 1.1, 0.8);
        }

        const nvrhi::TextureHandle depth = f.CreateTarget({kSize, kSize}, nvrhi::Format::R32_FLOAT);
        const nvrhi::TextureHandle color = f.CreateTarget({kSize, kSize}, renderer::GBuffer::kSceneColorFormat);
        const std::array<nvrhi::TextureHandle, 2> targets{depth, color};
        renderer::RelativeScene relative;
        for (int frame = 0; frame < 6; ++frame)
        {
            CAPTURE(frame);
            f.scene.camera->position = glm::dvec3(0.0123, 0.0071, 0.031) * static_cast<double>(frame);
            f.scene.camera->rotation = glm::angleAxis(0.05 * frame, glm::dvec3(0.0, 1.0, 0.0));
            std::vector<std::vector<std::byte>> readbacks;
            f.RunFrame(
                [&] { REQUIRE(resources->Apply(f.scene.assets)); },
                [&](rendercore::RenderGraph& graph) {
                    bindingSets.BeginFrame();
                    REQUIRE(relative.Build(f.scene));
                    if (frame == 0)
                    {
                        gpuScene->Invalidate();
                    }
                    const renderer::MeshTables& meshes = resources->GetMeshes();
                    gpuScene->Update(f.scene, relative, *resources, false);
                    buffers->AddUploadPass(graph,
                                           renderer::FrameBuffers::MakeViewConstants(
                                               relative.GetCamera(), SceneFixture::kNear, f.scene.camera->extent));
                    const renderer::SceneBufferIds sceneBuffers = gpuScene->AddUploadPass(graph);
                    REQUIRE(sceneBuffers.IsValid());
                    REQUIRE(bindings->Update(*buffers->GetViewBuffer(), *gpuScene, meshes,
                                             *resources->GetMaterials().GetBuffer()));
                    culling->Run(f.scene, *gpuScene, meshes,
                                 renderer::CullingView::FromCamera(relative.GetCamera(), SceneFixture::kNear,
                                                                   f.scene.camera->extent,
                                                                   renderer::CullingSettings::FromCVars(), false));
                    CHECK(culling->GetCounters().visibleInstances == 16);
                    renderer::SceneDrawLists lists;
                    lists.instances = culling->AddUploadPasses(graph);
                    const renderer::GBuffer gbuffer = renderer::GBuffer::Create(graph, f.scene.camera->extent);
                    passes->AddDepthPass(graph, gbuffer, *coreMaterials.programs, *gpuScene, meshes, sceneBuffers, lists, true);
                    passes->AddGBufferPass(graph, gbuffer, *coreMaterials.programs, *gpuScene, meshes, sceneBuffers,
                                           std::span(&lists, 1));

                    // Drawn, not copied: the RDG does not wait for the store of a read-only depth attachment when it
                    // changes the layout for a copy, which synchronization validation reports.
                    depthView->AddPass(graph, gbuffer, renderer::SceneDebugView::Depth,
                                       graph.ImportTexture("Depth", *depth));
                    const rendercore::RdgTextureId source = gbuffer.sceneColor;
                    const rendercore::RdgTextureId copy = graph.ImportTexture("Color", *color);
                    graph.AddPass("CopyOut", rendercore::RdgPassKind::Copy)
                        .Read(source, RdgAccess::CopyRead)
                        .Write(copy, RdgAccess::CopyWrite, RdgLoad::Discard)
                        .Execute([source, copy](const rendercore::RdgPassContext& pass) {
                            pass.GetCommandList().copyTexture(&pass.GetTexture(copy), {}, &pass.GetTexture(source),
                                                              {});
                        });
                },
                targets, readbacks);
            f.scene.assets.Clear();

            std::uint32_t covered = 0;
            std::uint32_t holes = 0;
            std::uint32_t extra = 0;
            for (std::size_t pixel = 0; pixel < std::size_t{kSize} * kSize; ++pixel)
            {
                const bool hasDepth = ReadAt<float>(readbacks[0], pixel * 4) != 0.0f;
                const auto alphaOfColor = ReadAt<std::uint16_t>(readbacks[1], pixel * 8 + 6);
                covered += hasDepth ? 1u : 0u;
                holes += hasDepth && alphaOfColor != kHalfOne ? 1u : 0u;
                extra += !hasDepth && alphaOfColor != 0 ? 1u : 0u;
            }
            CHECK(covered > kSize * kSize / 4);
            CHECK(covered < kSize * kSize);
            CHECK(holes == 0);
            CHECK(extra == 0);
        }
    });
}
