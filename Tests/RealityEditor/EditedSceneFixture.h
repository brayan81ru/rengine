#pragma once

#include "SerializationFixture.h"

#include <RealityEditor/Properties/PropertyObject.h>
#include <RealityEditor/Scene/IEditedScene.h>

// A scene to edit with a World and nothing else.
struct EditedSceneFixture : reality::editor::IEditedScene
{
    SerializationTypes types;
    SceneWorld scene{types};
    std::uint64_t generation = 0;

    reality::engine::SceneContext GetContext() noexcept override { return scene.Context(); }
    std::uint64_t GetGeneration() const noexcept override { return generation; }
    const reality::engine::RenderMeshInfo* FindMesh(reality::core::AssetId) const override { return nullptr; }

    reality::engine::SceneEntityId Id(reality::engine::Entity entity) { return scene.ids.GetOrCreate(entity); }
    reality::editor::PropertyObject Object(reality::engine::Entity entity)
    {
        return reality::editor::PropertyObject::Of(Id(entity));
    }
};
