#pragma once

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

// Registers the reflected types of RealityEngine: the components that are saved and the types of their properties,
// among them core::WorldTransform and core::AssetId. The names are those of the types without the namespace, and
// are stored in files: do not change them.
//
// Call it once per registry, before Freeze. Threads: see core::TypeRegistry.
class EngineTypes
{
public:
    EngineTypes() = delete;

    static void Register(core::TypeRegistry& registry);
};

} // namespace reality::engine
