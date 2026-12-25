#pragma once

#include <RealityEditor/Scene/EntityTemplate.h>
#include <RealityEngine/Scene/Entity.h>

namespace reality::engine
{
class World;
}

namespace reality::editor
{

// Makes the entities of the menu "Create", with the names, the places and the values of the previous editor
// (EditorLayer.cpp, CreateEntityWithMenuChoice), and the light units of this engine.
//
// CVar sys.Editor.Primitives: folder of the assets, as a logical path, with Cube.rmesh, Sphere.rmesh, Plane.rmesh and
// Capsule.rmesh. Defaults to "Editor/Primitives".
//
// Stateless. Threads: the Game Thread.
class EntityTemplates
{
public:
    EntityTemplates() = delete;

    // Such as "Point Light": the label of the menu and the name of the entity.
    static const char* GetName(EntityTemplate kind) noexcept;

    // Such as "create.pointLight", as in EditorMenus.
    static const char* GetCommand(EntityTemplate kind) noexcept;

    // Without parent. It records no undo: see SceneOperations::Create.
    static engine::Entity Create(engine::World& world, EntityTemplate kind);
};

} // namespace reality::editor
