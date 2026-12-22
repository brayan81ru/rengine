#include "SandboxScene.h"

#include "SandboxLog.h"
#include "SceneBuilder.h"
#include "SceneSettings.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/Camera/FreeCameraSystem.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/Scene/GameLoop.h>

#include <utility>

namespace reality::sandbox
{

std::unique_ptr<SandboxScene> SandboxScene::Create(const std::filesystem::path& assetDirectory,
                                                   core::ThreadPool& workers, core::InputSystem& input)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    auto source = core::LooseAssetSource::Open(assetDirectory, error);
    if (!source)
    {
        REALITY_LOG(LogSandbox, Warning, "No 3D scene without cooked assets");
        return nullptr;
    }
    return std::unique_ptr<SandboxScene>(new SandboxScene(std::move(source), workers, input));
}

SandboxScene::SandboxScene(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers,
                           core::InputSystem& input)
    : m_source(std::move(source))
    , m_loader(std::make_unique<core::AssetLoader>(*m_source, workers))
    , m_loop(std::make_unique<engine::GameLoop>())
    , m_extractor(std::make_unique<engine::SceneExtractor>(*m_loader))
{
    m_entities = SceneBuilder::Build(m_loop->GetWorld());
    auto freeCamera = std::make_unique<engine::FreeCameraSystem>(input);
    m_freeCamera = freeCamera.get();
    m_loop->GetSystems().Add(std::move(freeCamera), engine::SystemPhase::Update);
    m_loop->Start();
}

SandboxScene::~SandboxScene() = default;

void SandboxScene::SetCameraControl(bool isEnabled) noexcept
{
    m_freeCamera->SetTarget(isEnabled ? m_entities.camera : engine::kNullEntity);
}

void SandboxScene::ResetCamera()
{
    // It only fails under a parent, which the camera does not have.
    static_cast<void>(
        m_loop->GetWorld().GetTransforms().SetLocal(m_entities.camera, SceneBuilder::GetCameraPose()));
}

void SandboxScene::Update(std::chrono::steady_clock::time_point now)
{
    SceneSettings::Apply(m_loop->GetWorld(), m_entities);
    m_loop->Tick(now);
}

void SandboxScene::Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    m_extractor->Extract(m_loop->GetWorld(), m_entities.camera, extent, proxy);
}

} // namespace reality::sandbox
