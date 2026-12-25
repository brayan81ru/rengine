#include "SandboxScene.h"

#include "NightSceneBuilder.h"
#include "Reference/VillageMotion.h"
#include "Reference/VillageRoute.h"
#include "SandboxHud.h"
#include "SandboxLog.h"
#include "SandboxPaths.h"
#include "SandboxSceneFile.h"
#include "SceneBuilder.h"
#include "SceneSettings.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Camera/FreeCameraSystem.h>
#include <RealityEngine/Console/ConsoleArguments.h>
#include <RealityEngine/Console/ConsoleCommands.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>
#include <RealityEngine/Scene/GameLoop.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/TagComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
#include <utility>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarVillage("sys.Sandbox.Village", false, "Shows the reference scene of the measurements of performance.",
                             core::CVarFlags::StartupOnly);

// The meshes that can be selected, by the name that is shown.
constexpr std::string_view kPropMeshes[] = {"Props/MaterialGrid.rmesh", "Props/Crate.rmesh", "Props/Ball.rmesh",
                                           "Props/Knot.rmesh"};

// Where a name without directory goes. Empty if the system has no data folder, or the name is not valid.
std::filesystem::path GetSceneFile(const engine::ConsoleArguments& arguments)
{
    const std::string name = arguments.rest.empty() ? "Sandbox" : arguments.rest;
    std::optional<std::filesystem::path> file = core::Paths::FromUtf8(name);
    if (!file || file->is_absolute())
    {
        return file.value_or(std::filesystem::path());
    }
    if (!file->has_extension())
    {
        *file += ".rscene";
    }
    const std::filesystem::path directory = SandboxPaths::GetSceneDirectory();
    return directory.empty() ? directory : directory / *file;
}

} // namespace

std::unique_ptr<SandboxScene> SandboxScene::Create(const std::filesystem::path& assetDirectory,
                                                   core::ThreadPool& workers, core::InputSystem& input, bool isBenchmark)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    auto source = core::LooseAssetSource::Open(assetDirectory, error);
    if (!source)
    {
        REALITY_LOG(LogSandbox, Warning, "No 3D scene without cooked assets");
        return nullptr;
    }
    std::unique_ptr<SandboxScene> scene(new SandboxScene(std::move(source), workers, input));
    if (!isBenchmark && !CVarVillage.Get())
    {
        scene->BuildDemo();
    }
    else if (!scene->LoadVillage(assetDirectory / "Scenes" / "Village.rscene"))
    {
        return nullptr;
    }
    scene->m_loop->Start();
    return scene;
}

SandboxScene::SandboxScene(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers,
                           core::InputSystem& input)
    : m_source(std::move(source))
    , m_loader(std::make_unique<core::AssetLoader>(*m_source, workers))
    , m_loop(std::make_unique<engine::GameLoop>())
    , m_extractor(std::make_unique<engine::SceneExtractor>(*m_loader))
    , m_materials(m_extractor->GetMaterialParameters())
{
    auto freeCamera = std::make_unique<engine::FreeCameraSystem>(input);
    m_freeCamera = freeCamera.get();
    m_loop->GetSystems().Add(std::move(freeCamera), engine::SystemPhase::Update);
}

void SandboxScene::BuildDemo()
{
    m_hud = std::make_unique<SandboxHud>(*m_loader);
    m_entities = SceneBuilder::Build(m_loop->GetWorld());
    m_file = std::make_unique<SandboxSceneFile>(m_loop->GetWorld(), *m_loader);
    m_file->CreatePrefabInstances();
    FindEntities();
    // One of the balls, so that the outline is seen from the start.
    m_selected = m_entities.props.size();
    for (std::size_t i = 0; i <= std::min<std::size_t>(5, m_entities.props.size() - 1); ++i)
    {
        SelectNext();
    }
}

bool SandboxScene::LoadVillage(const std::filesystem::path& file)
{
    // It checks that there are a camera, a Sun and a sky. Only for the load: the village is neither saved nor changed.
    if (!SandboxSceneFile(m_loop->GetWorld(), *m_loader).Load(file))
    {
        return false;
    }
    engine::Registry& registry = m_loop->GetWorld().GetRegistry();
    m_entities.camera = registry.view<engine::CameraComponent>().front();
    m_entities.sun = registry.view<engine::DirectionalLightComponent>().front();
    m_entities.sky = registry.view<engine::EnvironmentComponent>().front();
    m_village = std::make_unique<VillageMotion>(m_loop->GetWorld());
    return true;
}

SandboxScene::~SandboxScene() = default;

void SandboxScene::RegisterCommands(engine::ConsoleCommands& commands)
{
    m_materials.RegisterCommands(commands);
    if (!m_file)
    {
        return;
    }
    commands.Add({"scene.save", "[file] saves the scene, by default as Sandbox.rscene in the user folder",
                  [this](const engine::ConsoleArguments& arguments, engine::ConsoleOutput&)
                  { static_cast<void>(m_file->Save(GetSceneFile(arguments))); }});
    commands.Add({"scene.load", "[file] loads a scene in place of the current one",
                  [this](const engine::ConsoleArguments& arguments, engine::ConsoleOutput&)
                  { LoadScene(GetSceneFile(arguments)); }});
}

void SandboxScene::LoadScene(const std::filesystem::path& file)
{
    // The entity that was selected is found again by its id.
    const engine::SceneEntityId selected = m_selected < m_entities.props.size()
        ? m_file->GetIds().Get(m_entities.props[m_selected].entity)
        : engine::SceneEntityId{};
    if (!m_file->Load(file))
    {
        return;
    }
    m_lights.Reset(m_loop->GetWorld());
    m_flashlight.Reset(m_loop->GetWorld());
    FindEntities();
    const engine::Entity entity = m_file->GetIds().Find(selected);
    const auto found = std::ranges::find(m_entities.props, entity, &SceneProp::entity);
    m_selected = static_cast<std::size_t>(found - m_entities.props.begin());
    if (found != m_entities.props.end())
    {
        m_loop->GetWorld().GetRegistry().emplace<engine::SelectedComponent>(entity);
    }
}

void SandboxScene::FindEntities()
{
    engine::Registry& registry = m_loop->GetWorld().GetRegistry();
    m_entities = {};
    m_entities.camera = registry.view<engine::CameraComponent>().front();
    m_entities.sun = registry.view<engine::DirectionalLightComponent>().front();
    m_entities.sky = registry.view<engine::EnvironmentComponent>().front();
    for (const auto [entity, mesh] : registry.view<engine::MeshComponent>().each())
    {
        for (const std::string_view path : kPropMeshes)
        {
            if (mesh.m_mesh == core::AssetId::FromPath(path))
            {
                m_entities.props.push_back({entity, path});
            }
        }
    }
    // Those of SandboxMotion are the Movable ones without a parent or a child, which the prefabs have.
    for (const auto [entity, mesh, transform, hierarchy] :
         registry.view<engine::MeshComponent, engine::TransformComponent, engine::HierarchyComponent>().each())
    {
        if (transform.GetMobility() == engine::Mobility::Movable && hierarchy.GetParent() == engine::kNullEntity
            && hierarchy.GetFirstChild() == engine::kNullEntity)
        {
            const bool isSpinner = mesh.m_mesh == core::AssetId::FromPath("Props/Block.rmesh");
            (isSpinner ? m_entities.spinner : m_entities.walker) = entity;
        }
    }
    for (const auto [entity, tags] : registry.view<engine::TagComponent>().each())
    {
        m_entities.bulb = tags.Has(NightSceneBuilder::kSwingingBulb) ? entity : m_entities.bulb;
    }
    // Views go backwards.
    std::ranges::reverse(m_entities.props);
}

void SandboxScene::SetCameraControl(bool isEnabled) noexcept
{
    m_freeCamera->SetTarget(isEnabled ? m_entities.camera : engine::kNullEntity);
}

void SandboxScene::ResetCamera()
{
    // It only fails under a parent, which the camera does not have.
    static_cast<void>(
        m_loop->GetWorld().GetTransforms().SetLocal(m_entities.camera, m_village ? VillageRoute::GetPose(0.0) : SceneBuilder::GetCameraPose()));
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
    if (m_village)
    {
        m_villageTime += static_cast<double>(seconds);
        m_village->Update(m_loop->GetWorld(), m_villageTime);
        m_loop->Tick(now);
        return;
    }
    m_file->Update();
    m_motion.Update(m_loop->GetWorld(), m_entities, seconds);
    m_lights.Update(m_loop->GetWorld(), seconds);
    m_flashlight.Update(m_loop->GetWorld(), m_entities.camera);
    m_loop->Tick(now);
    m_seconds = seconds;
    m_materials.Update(seconds);
    const std::optional<SelectionLabel> selection = GetSelection();
    m_gizmos.Update(seconds, selection ? std::optional(selection->position) : std::nullopt);
}

void SandboxScene::UpdateBenchmark(double time, double progress)
{
    REALITY_ASSERT(m_village);
    SceneSettings::Apply(m_loop->GetWorld(), m_entities);
    // It only fails under a parent, which the camera does not have.
    static_cast<void>(m_loop->GetWorld().GetTransforms().SetLocal(m_entities.camera, VillageRoute::GetPose(progress)));
    m_village->Update(m_loop->GetWorld(), time);
    m_loop->Tick(std::chrono::steady_clock::time_point(
        std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(time))));
}

engine::LoadProgress SandboxScene::GetLoadProgress() const
{
    return m_isExtracted ? m_extractor->GetLoadProgress() : engine::LoadProgress{.m_total = 0, .m_pending = 1};
}

void SandboxScene::Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    m_isExtracted = true;
    m_extractor->Extract(m_loop->GetWorld(), m_entities.camera, extent, proxy);
    if (!extent.IsEmpty() && !m_village)
    {
        m_gizmos.CopyTo(proxy.debugDraw);
        m_extractor->ExtractUi(m_hud->Build(extent, m_seconds), proxy);
    }
}

} // namespace reality::sandbox
