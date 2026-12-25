#include <RealityEngine/Transform/TransformComponent.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/TypeBuilder.h>

namespace reality::engine
{

void TransformComponent::SetLayer(std::uint8_t layer) noexcept
{
    REALITY_ASSERT(layer < LayerMask::kLayerCount);
    if (layer < LayerMask::kLayerCount)
    {
        m_layer = layer;
    }
}

void TransformComponent::RegisterType(core::TypeRegistry& registry)
{
    core::TypeBuilder<TransformComponent>(registry, "TransformComponent")
        .Meta("DisplayName", "Transform")
        .Meta("Tooltip", "Where the entity is, its layer and its mobility.")
        .Property<&TransformComponent::m_local>("Local",
            {{"DisplayName", "Local"}, {"Tooltip", "Relative to the parent."}})
        .Property<&TransformComponent::m_mobility>("Mobility",
            {{"DisplayName", "Mobility"}, {"Tooltip", "What of its lighting and shadows can be cached."}})
        .Property<&TransformComponent::m_layer>("Layer",
            {{"DisplayName", "Layer"}, {"Tooltip", "Visibility and physics layer."}, {"Min", 0.0}, {"Max", static_cast<double>(LayerMask::kLayerCount - 1)}});
}

} // namespace reality::engine
