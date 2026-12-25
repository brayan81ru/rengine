#pragma once

#include <RealityEditor/Properties/IPropertySource.h>

#include <string_view>

namespace reality::editor
{

class IEditedScene;

// The "TransformComponent" of the entities: "Local", "Local.Position", "Local.Rotation", "Local.Scale", "Mobility" and
// "Layer". Written only with TransformHierarchy, except the layer, with TransformComponent::SetLayer.
//
// Rejected: values that are not finite, a rotation that cannot be normalized (it normalizes the others, unless they already
// are, so that the undo restores the same bits), a layer out of range and any error of TransformHierarchy.
//
// Ownership: SceneEditState. The scene must outlive it. Threads: the Game Thread.
class TransformPropertySource final : public IPropertySource
{
public:
    static constexpr std::string_view kComponent = "TransformComponent";

    explicit TransformPropertySource(IEditedScene& scene) noexcept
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
