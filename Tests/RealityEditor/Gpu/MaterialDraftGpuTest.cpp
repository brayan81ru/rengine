// A material that is being edited is drawn as it will be once saved and cooked, and swapping it in while frames are in
// flight is valid Vulkan.
#include "MaterialProject.h"
#include "SceneReadback.h"
#include "ScopedCVar.h"
#include "ValidatedDevice.h"

#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Material/MaterialDocument.h>
#include <RealityEditor/Material/MaterialLivePreview.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/OffscreenImageExchange.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>

using namespace reality;
using namespace reality::editor;

namespace
{

constexpr rhi::Extent2D kSize{480, 320};
constexpr nvrhi::Format kFormat = nvrhi::Format::SBGRA8_UNORM;
constexpr int kFrames = 200; // For the loads, the pipelines and the history of the traced shadows.

template <class T>
void Set(MaterialDocument& document, const char* component, const char* path, const T& value)
{
    const PropertyHandle property{document.GetProperties(), {PropertyObject{}}, {component, path}};
    PropertyValue next = document.GetProperties().Read({}, property.GetAddress());
    REQUIRE(next.template Get<T>() != nullptr);
    *next.template Get<T>() = value;
    CHECK(document.GetSession().SetOnce(property, next) == PropertyWriteResult::Success);
}

// Pixels that differ by more than a few levels, the tolerance of the temporal noise.
std::size_t Different(const std::vector<std::byte>& a, const std::vector<std::byte>& b)
{
    REQUIRE(a.size() == b.size());
    std::size_t different = 0;
    for (std::size_t i = 0; i < a.size(); i += 4)
    {
        int largest = 0;
        for (std::size_t channel = 0; channel < 3; ++channel)
        {
            largest = std::max(largest, std::abs(std::to_integer<int>(a[i + channel])
                                                 - std::to_integer<int>(b[i + channel])));
        }
        different += largest > 4 ? 1u : 0u;
    }
    return different;
}

} // namespace

TEST_CASE("The draft of a material is the image of the saved and cooked one")
{
    const ScopedCVar sky("sys.Editor.Preview.Sky", std::string());
    const MaterialProject project;
    core::MaterialShaderRegistry shaders;
    core::CoreMaterialShaders::Register(shaders);
    shaders.Freeze();

    RunValidated([&](rhi::Device& device) {
        core::ThreadPool workers(core::ThreadPool::GetDefaultWorkerCount());
        AssetCatalog catalog(project.CatalogDesc(), workers);
        catalog.Wait();
        const auto session = SceneSession::Create(project.cooked, workers);
        REQUIRE(session);
        std::vector<std::string> errors;
        const auto document =
            MaterialDocument::Open(FindAsset(catalog, "Materials/Paint.rmat"), catalog, shaders, errors);
        REQUIRE(document);

        PreviewStage stage;
        const core::AssetId paint = core::AssetId::FromPath("Materials/Paint.rmat");
        stage.ShowMaterial(paint);
        stage.Update();
        EditorCamera camera;
        camera.SetPose(camera.GetPosition(), -35.0, -18.0);
        camera.Focus(glm::dvec3(stage.GetBounds().GetCenter()), 3.0);
        camera.SetOptics(stage.GetOptics());

        engine::OffscreenImageExchange images;
        auto renderer =
            engine::FrameRenderer::Create(device, kFormat, REALITY_SHADER_OUTPUT_DIR, workers, false, images);
        REQUIRE(renderer);
        REQUIRE(renderer->FinishCreation());
        editortests::SceneReadback readback(device);
        renderer->AddCapture(readback);
        const nvrhi::TextureHandle target = device.GetNvrhi().createTexture(
            nvrhi::TextureDesc()
                .setWidth(kSize.width)
                .setHeight(kSize.height)
                .setFormat(kFormat)
                .setIsRenderTarget(true)
                .setInitialState(nvrhi::ResourceStates::RenderTarget)
                .setKeepInitialState(true)
                .setDebugName("Material target"));
        rhi::FramesInFlight frames(device);
        engine::FrameProxy proxy;
        std::uint64_t key = 0; // A new one for each image, so that nothing of the previous one stays.
        const auto draw = [&] {
            ++key;
            for (int i = 1; i <= kFrames; ++i)
            {
                REQUIRE(frames.Begin());
                renderer->BeginFrame(frames);
                session->Update();
                session->ExtractPreview(stage.GetWorld(), camera, kSize, proxy.m_scene);
                proxy.m_scene.view.key = key;
                proxy.m_sceneExtent = kSize;
                proxy.m_sceneImage = renderer::ImGuiTextureId::Invalid;
                proxy.m_tag = i == kFrames ? 1 : 0;
                REQUIRE(renderer->ApplyResources(proxy));
                REQUIRE(renderer->Draw(*target, 1, proxy));
                frames.End();
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            CHECK(device.WaitIdle());
            return readback.Read();
        };

        const std::vector<std::byte> original = draw();
        MaterialLivePreview live(session->GetExtractor(), paint);
        // A draft: other faces and pipeline, another sampling.
        Set(*document, "Material", "TwoSided", true);
        Set(*document, "Material", "BlendMode", core::MaterialBlendMode::Masked);
        Set(*document, "Textures", "BaseColorTexture.Filter", core::MaterialFilter::Nearest);
        Set(*document, "Parameters", "BaseColorFactor", glm::vec4(0.1f, 0.6f, 0.2f, 1.0f));
        REQUIRE(document->GetDescription());
        live.Show(*document->GetDescription());
        const std::vector<std::byte> draft = draw();
        // Only values, on top of the draft.
        Set(*document, "Parameters", "MetallicFactor", 1.0f);
        Set(*document, "Parameters", "RoughnessFactor", 0.45f);
        live.Show(*document->GetDescription());
        const std::vector<std::byte> edited = draw();

        std::string error;
        REQUIRE_MESSAGE(document->Save(error), error);
        live.Commit();
        const std::vector<std::byte> saved = draw();
        project.Cook();
        REQUIRE(session->ReloadAssets(project.cooked));
        live.Stop();
        const std::vector<std::byte> cooked = draw();

        const std::size_t pixels = std::size_t{kSize.width} * kSize.height;
        MESSAGE("Pixels that differ, of " << pixels << ": draft " << Different(original, draft) << ", values "
                                          << Different(draft, edited) << ", saved " << Different(edited, saved)
                                          << ", cooked " << Different(edited, cooked));
        CHECK(Different(original, draft) > pixels / 20);
        CHECK(Different(draft, edited) > pixels / 50);
        CHECK(Different(edited, saved) < pixels / 200);
        CHECK(Different(edited, cooked) < pixels / 200);
    });
}
