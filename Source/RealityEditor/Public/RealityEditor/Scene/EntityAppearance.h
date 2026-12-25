#pragma once

#include <RealityEditorUI/Icons/Icon.h>
#include <RealityEngine/Scene/Entity.h>

#include <string>

namespace reality::engine
{
class World;
}

namespace reality::editorui
{
struct EditorPalette;
}

struct ImVec4;

namespace reality::editor
{

// How an entity is shown, decided by its most important component: camera, light, environment, mesh, or nothing.
//
// Stateless. Threads: the Game Thread.
class EntityAppearance
{
public:
    EntityAppearance() = delete;

    // engine::NameComponent, or the type if it has none or is empty.
    static std::string GetName(const engine::World& world, engine::Entity entity);

    static const char* GetType(const engine::World& world, engine::Entity entity); // "Point Light", "Mesh", "Entity"...
    static editorui::Icon GetIcon(const engine::World& world, engine::Entity entity);
    static ImVec4 GetIconColor(const engine::World& world, engine::Entity entity, const editorui::EditorPalette& palette);
};

} // namespace reality::editor
