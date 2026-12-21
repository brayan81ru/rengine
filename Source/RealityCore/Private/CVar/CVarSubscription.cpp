#include <RealityCore/CVar/CVarSubscription.h>

#include <RealityCore/CVar/CVarRegistry.h>

#include <utility>

namespace reality::core
{

CVarSubscription::CVarSubscription(CVarRegistry& registry, std::uint64_t id) noexcept
    : m_registry(&registry)
    , m_id(id)
{
}

CVarSubscription::~CVarSubscription()
{
    Reset();
}

CVarSubscription::CVarSubscription(CVarSubscription&& other) noexcept
    : m_registry(std::exchange(other.m_registry, nullptr))
    , m_id(std::exchange(other.m_id, 0))
{
}

CVarSubscription& CVarSubscription::operator=(CVarSubscription&& other) noexcept
{
    if (this != &other)
    {
        Reset();
        m_registry = std::exchange(other.m_registry, nullptr);
        m_id = std::exchange(other.m_id, 0);
    }
    return *this;
}

void CVarSubscription::Reset() noexcept
{
    // Cleared first: unsubscribing destroys the callback, which may own this object.
    CVarRegistry* registry = std::exchange(m_registry, nullptr);
    const std::uint64_t id = std::exchange(m_id, 0);
    if (registry != nullptr)
    {
        registry->Unsubscribe(id);
    }
}

} // namespace reality::core
