#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstdint>
#include <functional>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

// What can be found in the archive of a type that is not registered. The archives are already checked. Stateless.
class UnknownValues
{
public:
    UnknownValues() = delete;

    // Calls function with every id of an entity, which it may change.
    static void ForEachId(const core::TypeRegistry& types, std::vector<std::uint8_t>& archive,
                          const std::function<void(SceneEntityId&)>& function);

    // Appends the assets that it names.
    static void CollectAssets(const core::TypeRegistry& types, const std::vector<std::uint8_t>& archive,
                              std::vector<core::AssetId>& assets);
};

} // namespace reality::engine
