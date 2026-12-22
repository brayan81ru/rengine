#include "SandboxSceneFile.h"

#include "SandboxLog.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Reflection/EngineTypes.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneLoader.h>
#include <RealityEngine/Serialization/SceneSaver.h>
#include <RealityEngine/Serialization/SceneSerializer.h>
#include <RealityEngine/Transform/HierarchyComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <system_error>
#include <vector>

namespace reality::sandbox
{

namespace
{

// The demo is made by code, so its ids must be the same in every run: a saved scene refers to those of the prefab.
constexpr std::uint64_t kSceneSeed = 1;
constexpr std::uint64_t kPrefabSeed = 2;
// Far more than what a scene of the demo needs.
constexpr std::uintmax_t kMaxFileSize = 64ull * 1024ull * 1024ull;

const core::AssetId kTotem = core::AssetId::FromPath("Sandbox/Totem.rprefab");

std::string Describe(const engine::SceneError& error)
{
    constexpr const char* kNames[] = {"Success",          "InvalidFile",
                                      "NewerVersion",     "DuplicateId",
                                      "InvalidTransform", "PrefabNotReady",
                                      "PrefabFailed",     "InvalidPrefabRoot",
                                      "UnsupportedPrefabChange", "InvalidValue"};
    std::string text = kNames[static_cast<std::size_t>(error.m_result)];
    if (!error.m_component.empty())
    {
        text += " in " + error.m_component;
    }
    return text;
}

engine::Entity AddMesh(engine::World& world, const char* mesh, const core::WorldTransform& local, engine::Entity parent)
{
    const engine::Entity entity = world.Create();
    // Cannot fail: a new entity under a Movable one, or under none.
    static_cast<void>(world.GetTransforms().Add(entity, {.m_local = local, .m_parent = parent}));
    world.GetRegistry().emplace<engine::MeshComponent>(entity).m_mesh = core::AssetId::FromPath(mesh);
    return entity;
}

core::WorldTransform MakeTransform(const glm::dvec3& position, double scale, double yaw = 0.0)
{
    core::WorldTransform transform;
    transform.m_position = position;
    transform.m_scale = glm::dvec3(scale);
    transform.m_rotation = glm::angleAxis(glm::radians(yaw), glm::dvec3(0.0, 1.0, 0.0));
    return transform;
}

} // namespace

SandboxSceneFile::SandboxSceneFile(engine::World& world, core::AssetLoader& loader)
    : m_world(world)
    , m_ids(world, kSceneSeed)
    , m_prefabs(loader, m_types)
{
    engine::EngineTypes::Register(m_types);
    engine::EngineTypes::RegisterComponents(m_components, m_types);
    m_types.Freeze();

    engine::World editor;
    engine::SceneEntityIds ids(editor, kPrefabSeed);
    const engine::Entity base = AddMesh(editor, "Props/Crate.rmesh", {}, engine::kNullEntity);
    AddMesh(editor, "Props/Ball.rmesh", MakeTransform({0.0, 0.85, 0.0}, 0.7), base);
    engine::SceneData prefab;
    const engine::SceneError error =
        engine::SceneSaver({editor, ids, m_components, m_types, m_prefabs}).SavePrefab(base, prefab);
    if (error.IsSuccess())
    {
        m_prefabs.Set(kTotem, std::move(prefab));
    }
    else
    {
        REALITY_LOG(LogSandbox, Error, "Cannot make the prefab: {}", Describe(error));
    }
}

void SandboxSceneFile::CreatePrefabInstances()
{
    engine::SceneLoader loader(GetContext());
    engine::Entity plain = engine::kNullEntity;
    engine::Entity changed = engine::kNullEntity;
    if (!loader.Instantiate(kTotem, {.m_local = MakeTransform({-1.0, 0.35, 2.2}, 0.7)}, plain).IsSuccess()
        || !loader.Instantiate(kTotem, {.m_local = MakeTransform({1.2, 0.35, 2.2}, 0.7, 20.0)}, changed).IsSuccess())
    {
        REALITY_LOG(LogSandbox, Error, "Cannot create the instances of the prefab");
        return;
    }
    // The overrides of the second one.
    engine::Registry& registry = m_world.GetRegistry();
    const engine::Entity top = registry.get<engine::HierarchyComponent>(changed).GetFirstChild();
    registry.get<engine::MeshComponent>(top).m_mesh = core::AssetId::FromPath("Props/Crate.rmesh");
    static_cast<void>(m_world.GetTransforms().SetLocal(top, MakeTransform({0.0, 0.85, 0.0}, 0.7, 45.0)));
    AddMesh(m_world, "Props/Ball.rmesh", MakeTransform({0.0, 0.85, 0.0}, 0.6), top);
}

bool SandboxSceneFile::Save(const std::filesystem::path& file)
{
    engine::SceneData data;
    if (const engine::SceneError error = engine::SceneSaver(GetContext()).Save(data); !error.IsSuccess())
    {
        REALITY_LOG(LogSandbox, Error, "Cannot save the scene: {}", Describe(error));
        return false;
    }
    const std::vector<std::byte> bytes = engine::SceneSerializer(m_types).Write(data, core::AssetType::Scene);
    const std::string name = core::Paths::ToUtf8(file).value_or("?");
    if (bytes.empty() || !core::FileSystem::CreateDirectories(file.parent_path())
        || !core::FileSystem::WriteBinary(file, bytes))
    {
        REALITY_LOG(LogSandbox, Error, "Cannot write {}", name);
        return false;
    }
    std::size_t overrides = 0;
    for (const engine::PrefabInstanceData& instance : data.m_instances)
    {
        overrides += instance.m_overrides.size();
    }
    REALITY_LOG(LogSandbox, Info, "Scene saved to {}: {} bytes, {} entities, {} instances with {} overrides", name,
                bytes.size(), data.m_entities.size(), data.m_instances.size(), overrides);
    return true;
}

bool SandboxSceneFile::Load(const std::filesystem::path& file)
{
    const std::string name = core::Paths::ToUtf8(file).value_or("?");
    std::error_code sizeError;
    const std::uintmax_t size = std::filesystem::file_size(file, sizeError);
    core::AssetBuffer buffer = sizeError || size > kMaxFileSize
        ? core::AssetBuffer()
        : core::AssetBuffer::Allocate(static_cast<std::size_t>(size));
    if (buffer.IsEmpty() || !core::FileSystem::ReadExact(file, buffer.GetBytes()))
    {
        REALITY_LOG(LogSandbox, Error, "Cannot read {}", name);
        return false;
    }
    core::SceneView view;
    if (core::SceneView::Open(buffer.GetBytes(), view) != core::AssetReadResult::Success)
    {
        REALITY_LOG(LogSandbox, Error, "{} is not a scene, or is corrupt", name);
        return false;
    }
    engine::SceneData data;
    engine::SceneError error =
        engine::SceneSerializer(m_types).Read(view.GetArchive(), core::AssetType::Scene, data);
    m_prefabs.RequestAll(data);

    // Loaded apart first, so that a failure does not lose the current scene.
    if (error.IsSuccess())
    {
        engine::World trial;
        engine::SceneEntityIds ids(trial, kSceneSeed);
        error = engine::SceneLoader({trial, ids, m_components, m_types, m_prefabs}).Load(data);
        engine::Registry& registry = trial.GetRegistry();
        if (error.IsSuccess()
            && (registry.view<engine::CameraComponent>().size() == 0
                || registry.view<engine::DirectionalLightComponent>().size() == 0
                || registry.view<engine::EnvironmentComponent>().size() == 0))
        {
            REALITY_LOG(LogSandbox, Error, "{} lacks the camera, the Sun or the sky of the demo", name);
            return false;
        }
    }
    if (!error.IsSuccess())
    {
        REALITY_LOG(LogSandbox, Error, "Cannot load {}: {}", name, Describe(error));
        return false;
    }

    std::vector<engine::Entity> entities;
    for (const auto [entity] : m_world.GetRegistry().storage<engine::Entity>().each())
    {
        entities.push_back(entity);
    }
    for (const engine::Entity entity : entities)
    {
        if (m_world.IsAlive(entity)) // Destroyed with its parent otherwise.
        {
            m_world.Destroy(entity);
        }
    }
    error = engine::SceneLoader(GetContext()).Load(data);
    if (!error.IsSuccess())
    {
        REALITY_LOG(LogSandbox, Error, "Cannot load {}: {}", name, Describe(error));
        return false;
    }
    REALITY_LOG(LogSandbox, Info, "Scene loaded from {}: {} entities", name,
                m_world.GetRegistry().view<engine::Entity>().size());
    return true;
}

engine::SceneContext SandboxSceneFile::GetContext() noexcept
{
    return {m_world, m_ids, m_components, m_types, m_prefabs};
}

} // namespace reality::sandbox
