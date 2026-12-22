#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Scene/Registry.h>
#include <RealityEngine/Serialization/ComponentType.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace reality::engine
{

// The components that are saved in scenes and prefabs. One that is not here is never saved.
//
//   core::TypeRegistry types;
//   EngineTypes::Register(types);
//   ComponentRegistry components;
//   EngineTypes::RegisterComponents(components, types);
//   components.Register<HealthComponent>(types);    // Of the game, already in types.
//   types.Freeze();
//
// Ownership: the application. Lifetime: the TypeRegistry must outlive it.
// Threads: one thread until the registration ends; then every const function is safe from any thread.
class ComponentRegistry
{
public:
    ComponentRegistry() = default;

    ComponentRegistry(const ComponentRegistry&) = delete;
    ComponentRegistry& operator=(const ComponentRegistry&) = delete;

    // T must be registered in types, with one property at least, and types not frozen yet (asserted: it is not added).
    // Components without data cannot be saved.
    template <class T>
    void Register(core::TypeRegistry& types)
    {
        static_assert(!std::is_same_v<T, TransformComponent>, "SceneEntityData has the transform");
        static_assert(std::is_class_v<T> && !std::is_empty_v<T>);
        static_assert(std::is_default_constructible_v<T> && std::is_move_constructible_v<T>
                      && std::is_move_assignable_v<T>);

        const core::TypeInfo* const type = types.Find<T>();
        const core::TypeInfo* const arrayType = type != nullptr ? types.Resolve<std::vector<T>>() : nullptr;
        if (arrayType == nullptr)
        {
            REALITY_ASSERT_MSG(arrayType != nullptr, "Register the type of the component before, and then Freeze");
            return;
        }

        ComponentType component;
        component.m_name = type->m_name;
        component.m_type = type;
        component.m_arrayType = arrayType;
        component.m_makeArray = []() -> std::shared_ptr<void> { return std::make_shared<std::vector<T>>(); };
        component.m_get = [](Registry& registry, Entity entity) -> void* { return registry.try_get<T>(entity); };
        component.m_getConst = [](const Registry& registry, Entity entity) -> const void*
        { return registry.try_get<T>(entity); };
        component.m_set = [](Registry& registry, Entity entity, void* value)
        { registry.emplace_or_replace<T>(entity, std::move(*static_cast<T*>(value))); };
        component.m_notifyChange = [](Registry& registry, Entity entity) { registry.patch<T>(entity); };
        component.m_remove = [](Registry& registry, Entity entity) { registry.remove<T>(entity); };
        Add(component);
    }

    // nullptr if there is none. Valid until the next Register.
    const ComponentType* Find(std::string_view name) const noexcept;

    // Sorted by name, in byte order: the order in which they are saved. Valid until the next Register.
    std::span<const ComponentType> GetAll() const noexcept { return m_types; }

private:
    // Keeps the order. A type that is already there asserts and is not added.
    void Add(const ComponentType& component);

    std::vector<ComponentType> m_types;
};

} // namespace reality::engine
