#include "SandboxScene.h"

#include "SandboxHud.h"
#include "SandboxLog.h"
#include "SceneBuilder.h"
#include "SceneSettings.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/Camera/FreeCameraSystem.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>
#include <RealityEngine/Scene/GameLoop.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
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
    , m_hud(std::make_unique<SandboxHud>(*m_loader))
{
    m_entities = SceneBuilder::Build(m_loop->GetWorld());
    // One of the balls, so that the outline is seen from the start.
    m_selected = m_entities.props.size();
    for (std::size_t i = 0; i <= std::min<std::size_t>(5, m_entities.props.size() - 1); ++i)
    {
        SelectNext();
    }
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

void SandboxScene::SelectNext()
{
    engine::Registry& registry = m_loop->GetWorld().GetRegistry();
    const std::size_t count = m_entities.props.size();
    if (m_selected < count)
    {
        registry.remove<engine::SelectedComponent>(m_entities.props[m_selected].entity);
    }
    m_selected = (m_selected + 1) % (count + 1);
    if (m_selected < count)
    {
        registry.emplace<engine::SelectedComponent>(m_entities.props[m_selected].entity);
    }
}

std::optional<SelectionLabel> SandboxScene::GetSelection() const
{
    if (m_selected >= m_entities.props.size())
    {
        return std::nullopt;
    }
    const SceneProp& prop = m_entities.props[m_selected];
    const auto& transform =
        m_loop->GetWorld().GetRegistry().get<engine::WorldTransformComponent>(prop.entity).Get();
    return SelectionLabel{transform.m_position, prop.name};
}

void SandboxScene::Update(std::chrono::steady_clock::time_point now, float seconds)
{
    SceneSettings::Apply(m_loop->GetWorld(), m_entities);
    m_loop->Tick(now);
    m_seconds = seconds;
    const std::optional<SelectionLabel> selection = GetSelection();
    m_gizmos.Update(seconds, selection ? std::optional(selection->position) : std::nullopt);
}

void SandboxScene::Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    m_extractor->Extract(m_loop->GetWorld(), m_entities.camera, extent, proxy);
    if (!extent.IsEmpty())
    {
        m_gizmos.CopyTo(proxy.debugDraw);
        m_extractor->ExtractUi(m_hud->Build(extent, m_seconds), proxy);
    }
}

} // namespace reality::sandbox
