#include "CVar/CVarEntry.h"

#include <RealityCore/CVar/ICVar.h>

#include <bit>
#include <utility>

namespace reality::core
{
namespace
{

// Floats are compared bit by bit, so that -0.0 replaces 0.0 and a NaN default equals itself.
bool IsSameValue(const CVarValue& a, const CVarValue& b) noexcept
{
    const float* x = std::get_if<float>(&a);
    const float* y = std::get_if<float>(&b);
    if (x != nullptr && y != nullptr)
    {
        return std::bit_cast<std::uint32_t>(*x) == std::bit_cast<std::uint32_t>(*y);
    }
    return a == b;
}

} // namespace

CVarEntry::CVarEntry(ICVar& cvar)
    : m_cvar(&cvar)
    , m_acknowledged(cvar.GetDefaultValue())
{
    m_layers[static_cast<std::size_t>(CVarLayer::Default)] = m_acknowledged;
}

bool CVarEntry::IsLayerAllowed(CVarFlags flags, CVarLayer layer) noexcept
{
    if (layer == CVarLayer::Default)
    {
        return false;
    }
    if (layer == CVarLayer::Runtime && HasFlag(flags, CVarFlags::StartupOnly))
    {
        return false;
    }
    const bool isDevelopmentLayer =
        layer == CVarLayer::User || layer == CVarLayer::CommandLine || layer == CVarLayer::Runtime;
    return !(REALITY_SHIPPING && isDevelopmentLayer && HasFlag(flags, CVarFlags::DevelopmentOnly));
}

const CVarValue* CVarEntry::SetLayer(CVarLayer layer, std::optional<CVarValue> value)
{
    std::optional<CVarValue>& slot = m_layers[static_cast<std::size_t>(layer)];
    if (GetActiveLayer() > layer)
    {
        slot = std::move(value);
        return nullptr;
    }

    const CVarValue previous = GetEffectiveValue();
    slot = std::move(value);
    const CVarValue& current = GetEffectiveValue();
    return IsSameValue(previous, current) ? nullptr : &current;
}

const std::optional<CVarValue>& CVarEntry::GetLayer(CVarLayer layer) const noexcept
{
    return m_layers[static_cast<std::size_t>(layer)];
}

const CVarValue& CVarEntry::GetEffectiveValue() const noexcept
{
    return *m_layers[static_cast<std::size_t>(GetActiveLayer())];
}

CVarLayer CVarEntry::GetActiveLayer() const noexcept
{
    // The Default layer always has a value.
    std::size_t index = kLayerCount - 1;
    while (index > 0 && !m_layers[index])
    {
        --index;
    }
    return static_cast<CVarLayer>(index);
}

bool CVarEntry::AcknowledgeChange()
{
    const CVarValue& current = GetEffectiveValue();
    if (IsSameValue(m_acknowledged, current))
    {
        return false;
    }
    m_acknowledged = current;
    return true;
}

} // namespace reality::core
