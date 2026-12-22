#pragma once

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

class ComponentRegistry;

// Registers the reflected types of RealityEngine: the components that are saved and the types of their properties,
// among them core::WorldTransform, core::AssetId and EntityReference, and those of SceneSerializer. The names are those
// of the types without the namespace, and are stored in files: do not change them.
//
// Call it once per registry, before Freeze. Threads: see core::TypeRegistry.
class EngineTypes
{
public:
    EngineTypes() = delete;

    static void Register(core::TypeRegistry& registry);

    // Adds the components of the engine that scenes save. After Register, and before Freeze.
    static void RegisterComponents(ComponentRegistry& components, core::TypeRegistry& registry);
};

} // namespace reality::engine
