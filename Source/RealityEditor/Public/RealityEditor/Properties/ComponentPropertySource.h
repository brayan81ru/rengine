#pragma once

#include <RealityEditor/Properties/IPropertySource.h>

namespace reality::editor
{

class IEditedScene;

// The components of engine::ComponentRegistry. Not the transform: TransformPropertySource.
//
// Every Write goes to the component of that moment and calls ComponentType::m_notifyChange. The default value is the one of
// a component just constructed.
//
// Ownership: SceneEditState. The scene must outlive it. Threads: the Game Thread.
class ComponentPropertySource final : public IPropertySource
{
public:
    explicit ComponentPropertySource(IEditedScene& scene) noexcept
        : m_scene(scene)
    {
    }

    const core::TypeRegistry& GetTypes() const noexcept override;
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override;

private:
    IEditedScene& m_scene;
};

} // namespace reality::editor
