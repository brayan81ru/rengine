#include <RealityEngine/Transform/LayerRegistry.h>

#include <RealityCore/Log/Log.h>

#include "Scene/SceneLog.h"

namespace reality::engine
{

LayerRegistry::LayerRegistry()
{
    m_names[0] = "Default";
}

bool LayerRegistry::SetName(std::uint8_t layer, std::string_view name)
{
    if (layer >= LayerMask::kLayerCount)
    {
        return false;
    }
    const std::optional<std::uint8_t> owner = Find(name);
    if (owner && *owner != layer)
    {
        return false;
    }
    m_names[layer] = name;
    return true;
}

std::string_view LayerRegistry::GetName(std::uint8_t layer) const noexcept
{
    return layer < LayerMask::kLayerCount ? std::string_view(m_names[layer]) : std::string_view();
}

std::optional<std::uint8_t> LayerRegistry::Find(std::string_view name) const noexcept
{
    if (name.empty())
    {
        return std::nullopt;
    }
    for (std::uint8_t layer = 0; layer < LayerMask::kLayerCount; ++layer)
    {
        if (m_names[layer] == name)
        {
            return layer;
        }
    }
    return std::nullopt;
}

LayerMask LayerRegistry::GetMask(std::span<const std::string_view> names) const
{
    LayerMask mask;
    for (const std::string_view name : names)
    {
        if (const std::optional<std::uint8_t> layer = Find(name))
        {
            mask = mask | LayerMask::Of(*layer);
        }
        else
        {
            REALITY_LOG(LogScene, Warning, "Unknown layer name '{}'", name);
        }
    }
    return mask;
}

} // namespace reality::engine
