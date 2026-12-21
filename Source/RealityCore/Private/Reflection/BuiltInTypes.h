#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>

namespace reality::core
{

// Adds the types that every TypeRegistry starts with. Listed in TypeRegistry.h.
class BuiltInTypes
{
public:
    static void Register(TypeRegistry& registry);
};

} // namespace reality::core
