#include <RealityCore/Reflection/MetadataValidator.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Reflection/EngineTypes.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <doctest/doctest.h>

#include <memory>
#include <vector>

using namespace reality;

namespace
{

void CheckMetadata(const core::TypeInfo& type, const void* defaults)
{
    for (const core::MetadataIssue& issue : core::MetadataValidator::Validate(type, defaults))
    {
        FAIL_CHECK(issue.m_type << "." << issue.m_property << " [" << issue.m_key << "]: " << issue.m_message);
    }
}

} // namespace

TEST_CASE("Component metadata: every component of the engine is annotated for the editor")
{
    core::TypeRegistry types;
    engine::EngineTypes::Register(types);
    engine::ComponentRegistry components;
    engine::EngineTypes::RegisterComponents(components, types);
    types.Freeze();

    REQUIRE_FALSE(components.GetAll().empty());
    for (const engine::ComponentType& component : components.GetAll())
    {
        const std::shared_ptr<void> array = component.m_makeArray();
        component.m_arrayType->m_array.m_resize(array.get(), 1);
        CheckMetadata(*component.m_type, component.m_arrayType->m_array.m_getElement(array.get(), 0));
    }

    // Not in the ComponentRegistry: scenes save it apart.
    const engine::TransformComponent transform;
    CheckMetadata(*types.Find<engine::TransformComponent>(), &transform);
}
