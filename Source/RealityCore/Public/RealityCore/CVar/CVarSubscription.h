#pragma once

#include <cstdint>

namespace reality::core
{

class CVarRegistry;

// Keeps a change callback registered while it exists. Returned by CVarRegistry::Subscribe.
//
// Ownership: the subscriber owns it, normally as its last member, so that it is destroyed before
// whatever the callback uses.
// Lifetime: the registry must outlive it.
// Threads: must be destroyed on the thread that calls CVarRegistry::DispatchChanges. The callback
// is therefore never running, nor will run again, once the destructor returns. A callback may
// destroy its own subscription.
class CVarSubscription
{
public:
    CVarSubscription() noexcept = default;
    ~CVarSubscription();

    CVarSubscription(CVarSubscription&& other) noexcept;
    CVarSubscription& operator=(CVarSubscription&& other) noexcept;

    CVarSubscription(const CVarSubscription&) = delete;
    CVarSubscription& operator=(const CVarSubscription&) = delete;

    void Reset() noexcept;

private:
    friend class CVarRegistry;

    CVarSubscription(CVarRegistry& registry, std::uint64_t id) noexcept;

    CVarRegistry* m_registry = nullptr;
    std::uint64_t m_id = 0;
};

} // namespace reality::core
