#pragma once

#include "FakeAssetSource.h"
#include "MemoryLogSink.h"
#include "ScopedLogSink.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Reflection/EngineTypes.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/EntityReference.h>
#include <RealityEngine/Serialization/PrefabLibrary.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneLoader.h>
#include <RealityEngine/Serialization/SceneSaver.h>
#include <RealityEngine/Serialization/SceneSerializer.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// A component of a game, with what only a test needs: references, text and a nested array.
struct LinkComponent
{
    reality::engine::EntityReference m_target;
    std::vector<reality::engine::EntityReference> m_others;
    std::string m_text;
    float m_value = 1.0f;
};

// A second one, to add to instances.
struct MarkComponent
{
    std::int32_t m_number = 0;
};

// The types and the prefabs that several worlds share.
struct SerializationTypes
{
    reality::core::TypeRegistry types;
    reality::engine::ComponentRegistry components;
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};
    FakeAssetSource source;

    SerializationTypes()
    {
        namespace engine = reality::engine;
        engine::EngineTypes::Register(types);
        engine::EngineTypes::RegisterComponents(components, types);
        reality::core::TypeBuilder<LinkComponent>(types, "LinkComponent")
            .Property<&LinkComponent::m_target>("Target")
            .Property<&LinkComponent::m_others>("Others")
            .Property<&LinkComponent::m_text>("Text")
            .Property<&LinkComponent::m_value>("Value");
        reality::core::TypeBuilder<MarkComponent>(types, "MarkComponent").Property<&MarkComponent::m_number>("Number");
        components.Register<LinkComponent>(types);
        components.Register<MarkComponent>(types);
        types.Freeze();
    }

    std::size_t CountLog(std::string_view text) const
    {
        return static_cast<std::size_t>(std::ranges::count_if(
            log->m_entries, [text](const auto& entry) { return entry.m_message.find(text) != std::string::npos; }));
    }
};

// One world with all that is needed to save and load it.
struct SceneWorld
{
    explicit SceneWorld(SerializationTypes& shared, std::uint64_t seed = 1)
        : types(shared)
        , ids(world, seed)
        , workers(1)
        , loader(shared.source, workers)
        , prefabs(loader, shared.types)
    {
    }

    SerializationTypes& types;
    reality::engine::World world;
    reality::engine::SceneEntityIds ids;
    reality::core::ThreadPool workers;
    reality::core::AssetLoader loader;
    reality::engine::PrefabLibrary prefabs;

    reality::engine::SceneContext Context()
    {
        return {world, ids, types.components, types.types, prefabs};
    }

    reality::engine::Entity Add(const reality::core::WorldTransform& local = {},
                                reality::engine::Entity parent = reality::engine::kNullEntity)
    {
        const reality::engine::Entity entity = world.Create();
        REQUIRE(world.GetTransforms().Add(entity, {.m_local = local, .m_parent = parent})
                == reality::engine::TransformResult::Success);
        return entity;
    }

    template <class T>
    T& Get(reality::engine::Entity entity)
    {
        return world.GetRegistry().get<T>(entity);
    }

    reality::engine::EntityReference Reference(reality::engine::Entity entity)
    {
        return {ids.GetOrCreate(entity)};
    }

    std::size_t CountEntities() { return world.GetRegistry().view<reality::engine::Entity>().size(); }

    reality::engine::SceneData Save()
    {
        reality::engine::SceneData data;
        const reality::engine::SceneError error = reality::engine::SceneSaver(Context()).Save(data);
        REQUIRE(error.m_result == reality::engine::SceneResult::Success);
        return data;
    }

    reality::engine::SceneData SavePrefab(reality::engine::Entity root)
    {
        reality::engine::SceneData data;
        const reality::engine::SceneError error = reality::engine::SceneSaver(Context()).SavePrefab(root, data);
        REQUIRE(error.m_result == reality::engine::SceneResult::Success);
        return data;
    }

    reality::engine::SceneResult Load(const reality::engine::SceneData& data)
    {
        return reality::engine::SceneLoader(Context()).Load(data).m_result;
    }

    reality::engine::Entity Instantiate(reality::core::AssetId prefab,
                                        const reality::engine::TransformDesc& desc = {})
    {
        reality::engine::Entity root = reality::engine::kNullEntity;
        const reality::engine::SceneError error =
            reality::engine::SceneLoader(Context()).Instantiate(prefab, desc, root);
        REQUIRE(error.m_result == reality::engine::SceneResult::Success);
        return root;
    }

    // Waits for the prefab to stop loading.
    reality::core::AssetLoadStatus Wait(reality::core::AssetId prefab)
    {
        prefabs.Request(prefab);
        while (prefabs.GetStatus(prefab) == reality::core::AssetLoadStatus::Pending)
        {
            prefabs.Update();
            std::this_thread::yield();
        }
        return prefabs.GetStatus(prefab);
    }

    std::vector<std::byte> Write(const reality::engine::SceneData& data,
                                 reality::core::AssetType type = reality::core::AssetType::Scene) const
    {
        return reality::engine::SceneSerializer(types.types).Write(data, type);
    }
};

// The data that a whole file gives.
inline reality::engine::SceneError ReadScene(const SerializationTypes& types, const std::vector<std::byte>& file,
                                             reality::engine::SceneData& data,
                                             reality::core::AssetType type = reality::core::AssetType::Scene)
{
    reality::core::AssetBuffer buffer = reality::core::AssetBuffer::Allocate(file.size());
    std::ranges::copy(file, buffer.GetBytes().begin());
    std::span<const std::byte> archive;
    reality::core::SceneView scene;
    reality::core::PrefabView prefab;
    if (type == reality::core::AssetType::Scene)
    {
        REQUIRE(reality::core::SceneView::Open(buffer.GetBytes(), scene) == reality::core::AssetReadResult::Success);
        archive = scene.GetArchive();
    }
    else
    {
        REQUIRE(reality::core::PrefabView::Open(buffer.GetBytes(), prefab)
                == reality::core::AssetReadResult::Success);
        archive = prefab.GetArchive();
    }
    return reality::engine::SceneSerializer(types.types).Read(archive, type, data);
}
