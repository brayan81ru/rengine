// The renderer with a library that has workers: what it draws while pipelines are missing, and what it requests.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../../RealityRenderCore/Gpu/WorkerBlocker.h"
#include "RendererFixture.h"
#include "TestMaterialShaders.h"

#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/PipelineCreationBan.h>
#include <RealityRHI/Device/PipelineCreationMonitor.h>
#include <RealityRenderCore/Shaders/IShaderSource.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace reality;
using renderer::SceneDebugView;

namespace
{

// So that the other value of its option is not among those that are requested from the start.
void RegisterStripes(core::MaterialShaderRegistry& registry)
{
    REQUIRE(registry.AddShader(TestMaterialShaders::MakeStripes()));
}

// The shaders of the build, without those of one file.
class IncompleteShaders final : public rendercore::IShaderSource
{
public:
    explicit IncompleteShaders(std::string missing)
        : m_missing(std::move(missing))
    {
    }

    bool Load(const rendercore::ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const override
    {
        if (key.path == m_missing)
        {
            error = "taken out by the test";
            return false;
        }
        return m_directory.Load(key, spirv, error);
    }

private:
    rendercore::ShaderDirectory m_directory{REALITY_SHADER_OUTPUT_DIR};
    std::string m_missing;
};

} // namespace

TEST_CASE("Background pipelines: a new program is grey or hidden while it is created, and never in the thread that draws")
{
    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(1);
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM, 64, 64, &RegisterStripes, &workers);
        const core::AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.Render(SceneDebugView::BaseColor); // Requests the pipeline of the view.
        f.pipelines.WaitAll();
        const Image::Pixel empty = f.Render(SceneDebugView::BaseColor).At(32, 32);

        const std::uint64_t banned = rhi::PipelineCreationMonitor::GetStats().banned;
        const rhi::PipelineCreationBan ban;
        WorkerBlocker blocker(workers);
        const core::AssetId material = f.AddMaterial("Plain", MaterialBuilder(TestMaterialShaders::kStripes)
                                                                  .Option("MATERIAL_STRIPES", 0)
                                                                  .Parameter("Emission", {1.0f, 0.0f, 0.0f}));
        f.AddInstance(quad, material, {0.0, 0.0, -1.5});
        const Image::Pixel grey = f.Render(SceneDebugView::BaseColor).At(32, 32);
        CHECK(f.pipelines.GetStats().pendingCount != 0);
        CHECK_FALSE(Image::IsClose(grey, empty));
        {
            const ScopedCVar hide("r.Pipelines.HideUnready", true);
            CHECK(Image::IsClose(f.Render(SceneDebugView::BaseColor).At(32, 32), empty));
        }
        CHECK(Image::IsClose(f.Render(SceneDebugView::BaseColor).At(32, 32), grey));

        blocker.Release();
        for (int i = 0; i < 2000 && f.pipelines.GetStats().pendingCount != 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            f.pipelines.Update();
        }
        CHECK(f.pipelines.GetStats().pendingCount == 0);
        CHECK_FALSE(Image::IsClose(f.Render(SceneDebugView::BaseColor).At(32, 32), grey));
        CHECK(rhi::PipelineCreationMonitor::GetStats().banned == banned);
    });
}

TEST_CASE("Background pipelines: a prepared program needs no more pipelines when its material arrives")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM, 64, 64, &RegisterStripes);
        const std::uint32_t before = f.pipelines.GetStats().readyCount;
        const std::array<core::MaterialProgramRef, 1> refs{{{TestMaterialShaders::kStripes, {{"MATERIAL_STRIPES", 0}}}}};
        f.sceneRenderer->Prewarm(refs);
        const std::uint32_t prepared = f.pipelines.GetStats().readyCount;
        CHECK(prepared > before);
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()),
                      f.AddMaterial("Plain", MaterialBuilder(TestMaterialShaders::kStripes).Option("MATERIAL_STRIPES", 0)),
                      {0.0, 0.0, -1.5});
        f.Render(SceneDebugView::None);
        CHECK(f.pipelines.GetStats().readyCount == prepared);
    });
}

TEST_CASE("Background pipelines: a program that the list did not have is told apart, to record it")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM, 64, 64, &RegisterStripes);
        f.sceneRenderer->Prewarm({});
        const core::AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.AddInstance(quad, core::AssetId{}, {0.0, 0.0, -1.5});
        f.Render(SceneDebugView::None);
        CHECK(f.sceneRenderer->GetUnforeseenPrograms().empty());
        f.AddInstance(quad,
                      f.AddMaterial("Plain", MaterialBuilder(TestMaterialShaders::kStripes).Option("MATERIAL_STRIPES", 0)),
                      {0.0, 0.0, -1.5});
        f.Render(SceneDebugView::None);
        REQUIRE(f.sceneRenderer->GetUnforeseenPrograms().size() == 1);
        CHECK(f.sceneRenderer->GetUnforeseenPrograms()[0]
              == core::MaterialProgramRef{TestMaterialShaders::kStripes, {{"MATERIAL_STRIPES", 0}}});
    });
}

TEST_CASE("Background pipelines: nothing of rays nor of mesh shaders is asked for on a device without them")
{
    const ScopedCVar rays("r.RayTracing.Enabled", true);
    const ScopedCVar disabled("r.Device.DisabledFeatures", std::string("RayQuery,MeshShader"));
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), core::AssetId{}, {0.0, 0.0, -1.5});
        f.scene.directionalLights.emplace_back();
        f.Render(SceneDebugView::None);
        CHECK(f.pipelines.GetStats().failedCount == 0);
        for (const rendercore::ShaderKey& key : f.shaders.GetKeys())
        {
            CAPTURE(key.path);
            CHECK(key.stage != nvrhi::ShaderType::Mesh);
            CHECK(key.path.find("RayTrac") == std::string::npos);
            CHECK(key.path.find("RayShadow") == std::string::npos);
        }
    });
}

TEST_CASE("Background pipelines: the renderer does not start without a pipeline that every image needs, and says which one")
{
    RunValidated([](rhi::Device& device) {
        const auto log = std::make_shared<MemoryLogSink>();
        const ScopedLogSink scopedLog(log);
        const IncompleteShaders source("Tonemap/Tonemap");
        rendercore::GeneratedShaderSource generated(source, "Generated/");
        rendercore::ShaderLibrary shaders(device, generated);
        core::ThreadPool workers(2);
        rendercore::PipelineLibrary pipelines(device, shaders, workers);
        const auto tables = rhi::BindlessTables::Create(device);
        REQUIRE(tables);
        rhi::SamplerCache samplers(device);
        const auto registry = RendererFixture::MakeMaterialShaders(nullptr);
        const auto sceneRenderer = renderer::SceneRenderer::Create(device, pipelines, *tables, samplers, *registry, generated,
                                                                   nvrhi::Format::RGBA8_UNORM);
        pipelines.WaitAll();
        CHECK((!sceneRenderer || !sceneRenderer->FinishCreation()));
        bool isNamed = false;
        for (const auto& entry : log->m_entries)
        {
            isNamed = isNamed || entry.m_message.find("Tonemap/Tonemap") != std::string::npos;
        }
        CHECK(isNamed);
    });
}
