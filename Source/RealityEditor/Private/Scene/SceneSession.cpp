#include <RealityEditor/Scene/SceneSession.h>

#include <RealityEditor/Picking/PickMeshes.h>

#include "../EditorLogCategories.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Scene/DefaultScene.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/Reflection/EngineTypes.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabLibrary.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneLoader.h>
#include <RealityEngine/Serialization/SceneSerializer.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <optional>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr std::uintmax_t kMaxFileSize = 256ull * 1024ull * 1024ull;
constexpr const char* kUntitled = "Untitled";

const char* Describe(engine::SceneResult result) noexcept
{
    switch (result)
    {
    case engine::SceneResult::Success: return "no error";
    case engine::SceneResult::InvalidFile: return "the file is corrupt or is not a scene";
    case engine::SceneResult::NewerVersion: return "it was saved by a newer version";
    case engine::SceneResult::DuplicateId: return "two entities have the same id";
    case engine::SceneResult::InvalidTransform: return "a transform is not valid";
    case engine::SceneResult::PrefabNotReady: return "a prefab is not loaded";
    case engine::SceneResult::PrefabFailed: return "a prefab of the scene cannot be loaded";
    case engine::SceneResult::InvalidPrefabRoot: return "a prefab has no transform in its root";
    case engine::SceneResult::UnsupportedPrefabChange: return "a change of a prefab is not supported";
    case engine::SceneResult::InvalidValue: return "a value is not valid";
    case engine::SceneResult::UnknownComponentConflict: return "two versions of an unknown component are mixed";
    }
    return "unknown error";
}

engine::Entity FindCamera(const engine::World& world)
{
    const auto view = world.GetRegistry().view<const engine::CameraComponent>();
    return view.empty() ? engine::kNullEntity : view.front();
}

} // namespace

struct SceneSession::Impl
{
    struct Scene
    {
        explicit Scene()
            : ids(world)
        {
        }

        engine::World world;
        engine::SceneEntityIds ids;
    };

    Impl(std::unique_ptr<core::LooseAssetSource> assets, core::ThreadPool& workers)
        : source(std::move(assets))
        , threads(workers)
        , loader(std::make_unique<core::AssetLoader>(*source, workers))
        , extractor(*loader)
    {
        prefabs.emplace(*loader, types);
        pickMeshes.emplace(*loader);
        engine::EngineTypes::Register(types);
        engine::EngineTypes::RegisterComponents(components, types);
        types.Freeze();
    }

    void Fail(std::string reason, const std::filesystem::path& path)
    {
        pendingRecovery.reset();
        status = SceneSessionStatus::Failed;
        error = "Cannot open " + core::Paths::ToUtf8(path).value_or("?") + ": " + reason;
        pending.reset();
        REALITY_LOG(LogEditor, Error, "{}", error);
    }

    void SetFile(const std::filesystem::path& path)
    {
        file = path;
        name = file.empty() ? std::string(kUntitled) : core::Paths::ToUtf8(file.stem()).value_or("?");
    }

    // Loads the pending scene once its prefabs are not being loaded any more.
    void FinishOpen()
    {
        for (const engine::PrefabInstanceData& instance : pending->m_instances)
        {
            if (prefabs->GetStatus(instance.m_prefab) == core::AssetLoadStatus::Pending)
            {
                return;
            }
        }
        auto next = std::make_unique<Scene>();
        const engine::SceneError result =
            engine::SceneLoader({next->world, next->ids, components, types, *prefabs}).Load(*pending);
        if (!result.IsSuccess())
        {
            Fail(Describe(result.m_result), pendingFile);
            return;
        }
        next->world.GetTransforms().Update();
        scene = std::move(next);
        isRecovered = pendingRecovery.has_value();
        SetFile(pendingRecovery ? *pendingRecovery : pendingFile);
        pendingRecovery.reset();
        status = SceneSessionStatus::Ready;
        pending.reset();
        ++generation;
        REALITY_LOG(LogEditor, Info, "Scene {} opened", name);
    }

    std::unique_ptr<core::LooseAssetSource> source;
    core::ThreadPool& threads;
    std::unique_ptr<core::AssetLoader> loader; // Of source.
    core::TypeRegistry types;
    engine::ComponentRegistry components;
    std::optional<engine::PrefabLibrary> prefabs; // Optionals, so that their addresses stay with another loader.
    engine::SceneExtractor extractor;
    std::optional<PickMeshes> pickMeshes;
    std::unique_ptr<Scene> scene;
    std::optional<engine::SceneData> pending;
    std::filesystem::path pendingFile;
    std::optional<std::filesystem::path> pendingRecovery; // The file of the recovered scene.
    bool isRecovered = false;
    std::filesystem::path file;
    std::string name = kUntitled;
    std::string error;
    SceneSessionStatus status = SceneSessionStatus::Ready;
    std::uint64_t generation = 0;
};

SceneSession::SceneSession(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

SceneSession::~SceneSession() = default;

std::unique_ptr<SceneSession> SceneSession::Create(const std::filesystem::path& assetDirectory,
                                                   core::ThreadPool& workers)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    auto source = core::LooseAssetSource::Open(assetDirectory, error);
    if (!source)
    {
        REALITY_LOG(LogEditor, Warning, "There are no cooked assets in {}: no scene",
                    core::Paths::ToUtf8(assetDirectory).value_or("?"));
        return nullptr;
    }
    std::unique_ptr<SceneSession> session(new SceneSession(std::make_unique<Impl>(std::move(source), workers)));
    session->New();
    return session;
}

bool SceneSession::ReloadAssets(const std::filesystem::path& assetDirectory)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    auto source = core::LooseAssetSource::Open(assetDirectory, error);
    if (!source)
    {
        REALITY_LOG(LogEditor, Error, "The assets of {} cannot be read",
                    core::Paths::ToUtf8(assetDirectory).value_or("?"));
        return false;
    }
    Impl& impl = *m_impl;
    auto loader = std::make_unique<core::AssetLoader>(*source, impl.threads);
    impl.pickMeshes.emplace(*loader);
    impl.prefabs.emplace(*loader, impl.types);
    impl.extractor.SetLoader(*loader);
    impl.loader = std::move(loader); // Before its source.
    impl.source = std::move(source);
    if (impl.pending)
    {
        impl.prefabs->RequestAll(*impl.pending);
    }
    const auto instances = impl.scene->world.GetRegistry().view<const engine::PrefabInstanceComponent>();
    for (const engine::Entity entity : instances)
    {
        const core::AssetId prefab = instances.get<const engine::PrefabInstanceComponent>(entity).m_prefab;
        if (prefab.m_value != 0)
        {
            impl.prefabs->Request(prefab);
        }
    }
    return true;
}

void SceneSession::New()
{
    Impl& impl = *m_impl;
    impl.scene = std::make_unique<Impl::Scene>();
    DefaultScene::Populate(impl.scene->world);
    impl.scene->world.GetTransforms().Update();
    impl.pending.reset();
    impl.pendingRecovery.reset();
    impl.isRecovered = false;
    impl.SetFile({});
    impl.error.clear();
    impl.status = SceneSessionStatus::Ready;
    ++impl.generation;
}

void SceneSession::Open(const std::filesystem::path& file)
{
    Impl& impl = *m_impl;
    impl.error.clear();
    impl.pending.reset();
    impl.pendingRecovery.reset();
    // Absolute, so that it can be opened again whatever the current directory is then.
    std::error_code pathError;
    std::filesystem::path path = std::filesystem::absolute(file, pathError);
    if (pathError)
    {
        path = file;
    }
    std::error_code sizeError;
    const std::uintmax_t size = std::filesystem::file_size(path, sizeError);
    core::AssetBuffer buffer = sizeError || size > kMaxFileSize
        ? core::AssetBuffer()
        : core::AssetBuffer::Allocate(static_cast<std::size_t>(size));
    if (buffer.IsEmpty() || !core::FileSystem::ReadExact(path, buffer.GetBytes()))
    {
        impl.Fail("the file cannot be read", path);
        return;
    }
    core::SceneView view;
    if (core::SceneView::Open(buffer.GetBytes(), view) != core::AssetReadResult::Success)
    {
        impl.Fail(Describe(engine::SceneResult::InvalidFile), path);
        return;
    }
    engine::SceneData data;
    const engine::SceneError result =
        engine::SceneSerializer(impl.types).Read(view.GetArchive(), core::AssetType::Scene, data);
    if (!result.IsSuccess())
    {
        impl.Fail(Describe(result.m_result), path);
        return;
    }
    impl.prefabs->RequestAll(data);
    impl.pending = std::move(data);
    impl.pendingFile = path;
    impl.status = SceneSessionStatus::Opening;
    impl.FinishOpen();
}

void SceneSession::OpenRecovery(const std::filesystem::path& copy, const std::filesystem::path& original)
{
    Open(copy);
    Impl& impl = *m_impl;
    if (impl.status == SceneSessionStatus::Opening)
    {
        impl.pendingRecovery = original;
    }
    else if (impl.status == SceneSessionStatus::Ready)
    {
        // Open finished at once.
        impl.isRecovered = true;
        impl.SetFile(original);
    }
}

void SceneSession::SetFile(const std::filesystem::path& file)
{
    std::error_code error;
    std::filesystem::path path = file.empty() ? file : std::filesystem::absolute(file, error);
    m_impl->SetFile(error ? file : path);
    m_impl->isRecovered = false;
}

void SceneSession::ClearError() noexcept
{
    if (m_impl->status == SceneSessionStatus::Failed)
    {
        m_impl->status = SceneSessionStatus::Ready;
        m_impl->error.clear();
    }
}

bool SceneSession::IsRecovered() const noexcept
{
    return m_impl->isRecovered;
}

SceneSessionStatus SceneSession::GetStatus() const noexcept
{
    return m_impl->status;
}

const std::string& SceneSession::GetError() const noexcept
{
    return m_impl->error;
}

const std::string& SceneSession::GetName() const noexcept
{
    return m_impl->name;
}

const std::filesystem::path& SceneSession::GetFile() const noexcept
{
    return m_impl->file;
}

std::uint64_t SceneSession::GetGeneration() const noexcept
{
    return m_impl->generation;
}

engine::World& SceneSession::GetWorld() noexcept
{
    return m_impl->scene->world;
}

const engine::World& SceneSession::GetWorld() const noexcept
{
    return m_impl->scene->world;
}

engine::SceneContext SceneSession::GetContext() noexcept
{
    return {m_impl->scene->world, m_impl->scene->ids, m_impl->components, m_impl->types, *m_impl->prefabs};
}

std::size_t SceneSession::GetEntityCount() const
{
    return m_impl->scene->world.GetRegistry().view<engine::Entity>().size();
}

const engine::RenderMeshInfo* SceneSession::FindMesh(core::AssetId mesh) const
{
    return m_impl->extractor.FindMesh(mesh);
}

PickMeshes& SceneSession::GetPickMeshes() noexcept
{
    return *m_impl->pickMeshes;
}

engine::CameraComponent SceneSession::GetViewOptics() const
{
    const engine::World& world = GetWorld();
    const engine::Entity camera = FindCamera(world);
    return camera == engine::kNullEntity ? engine::CameraComponent{}
                                         : world.GetRegistry().get<engine::CameraComponent>(camera);
}

bool SceneSession::GetStartPose(EditorCamera& camera) const
{
    const engine::World& world = GetWorld();
    const engine::Entity entity = FindCamera(world);
    if (entity == engine::kNullEntity || !world.GetRegistry().all_of<engine::WorldTransformComponent>(entity))
    {
        return false;
    }
    const core::WorldTransform pose = world.GetTransforms().GetWorld(entity);
    const glm::dvec3 forward = pose.m_rotation * glm::dvec3(0.0, 0.0, -1.0);
    camera.SetPose(pose.m_position, glm::degrees(std::atan2(forward.x, -forward.z)),
                   glm::degrees(std::asin(std::clamp(forward.y, -1.0, 1.0))));
    return true;
}

void SceneSession::Update()
{
    m_impl->prefabs->Update();
    if (m_impl->pending)
    {
        m_impl->FinishOpen();
    }
    m_impl->scene->world.FlushDestroyed();
    m_impl->scene->world.GetTransforms().Update();
}

void SceneSession::Extract(const EditorCamera& camera, rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    m_impl->extractor.Extract(m_impl->scene->world, engine::kNullEntity, extent, proxy);
    if (!extent.IsEmpty())
    {
        proxy.camera = camera.MakeProxy(extent);
    }
}

} // namespace reality::editor
