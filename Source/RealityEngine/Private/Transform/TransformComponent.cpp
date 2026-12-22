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
        .Property<&TransformComponent::m_local>("Local")
        .Property<&TransformComponent::m_mobility>("Mobility")
        .Property<&TransformComponent::m_layer>("Layer");
}

} // namespace reality::engine
