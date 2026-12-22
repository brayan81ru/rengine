#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Scene/Registry.h>

#include <memory>
#include <string_view>

namespace reality::core
{
struct TypeInfo;
}

namespace reality::engine
{

// What can be done with a type of component without knowing it in C++. Made by ComponentRegistry::Register.
//
// Lifetime: the one of its ComponentRegistry. Threads: immutable; the calls follow the rules of World.
struct ComponentType
{
    std::string_view m_name; // The one of m_type. Stored in files.
    const core::TypeInfo* m_type = nullptr;
    const core::TypeInfo* m_arrayType = nullptr; // Of std::vector<T>.

    // An empty std::vector<T>, for m_arrayType. Its elements are values that can be read, compared and set.
    std::shared_ptr<void> (*m_makeArray)() = nullptr;

    // nullptr if the entity does not have it. Valid while no component of the type is removed.
    void* (*m_get)(Registry& registry, Entity entity) = nullptr;
    const void* (*m_getConst)(const Registry& registry, Entity entity) = nullptr;

    // Adds or replaces it, by moving from value, a T.
    void (*m_set)(Registry& registry, Entity entity, void* value) = nullptr;

    // Tells the listeners of the registry that m_get was used to change it. The entity must have it.
    void (*m_notifyChange)(Registry& registry, Entity entity) = nullptr;

    // Nothing if it does not have it.
    void (*m_remove)(Registry& registry, Entity entity) = nullptr;
};

} // namespace reality::engine
