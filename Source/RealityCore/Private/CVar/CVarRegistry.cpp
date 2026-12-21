#include <RealityCore/CVar/CVarRegistry.h>

#include "CVar/CVarEntry.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogCategoryMacros.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

namespace reality::core
{
namespace
{

REALITY_DEFINE_LOG_CATEGORY(LogCVar, "CVar", Info);

// Dot-separated, non-empty parts of ASCII letters, digits and '_'.
bool IsValidName(std::string_view name) noexcept
{
    bool isPartEmpty = true;
    for (const char c : name)
    {
        if (c == '.')
        {
            if (isPartEmpty)
            {
                return false;
            }
            isPartEmpty = true;
            continue;
        }
        const bool isAllowed =
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!isAllowed)
        {
            return false;
        }
        isPartEmpty = false;
    }
    return !isPartEmpty;
}

// An assignment that could not be applied. Logged once the lock is released, since a log sink may
// use the registry.
struct Refusal
{
    std::string m_name;
    std::string m_value;
    const char* m_reason;
};

constexpr const char* kForbidden = "forbidden by its flags";
constexpr const char* kInvalid = "invalid value";
constexpr const char* kBadName = "malformed name";

void LogRefusals(const std::vector<Refusal>& refusals)
{
    for (const Refusal& refusal : refusals)
    {
        REALITY_LOG(LogCVar, Warning, "Ignored {} = '{}': {}", refusal.m_name, refusal.m_value, refusal.m_reason);
    }
}

} // namespace

struct CVarRegistry::Impl
{
    using PendingLayer = std::map<std::string, std::string, std::less<>>; // Name and text value.

    mutable std::mutex m_mutex;
    // Keys view the names of the CVars, which have static storage duration.
    std::map<std::string_view, CVarEntry> m_entries;
    // Assignments to names that are not registered yet.
    std::array<PendingLayer, CVarEntry::kLayerCount> m_pending;
    // Entries changed since the last dispatch. Capacity for all of them, so Set never allocates.
    std::vector<CVarEntry*> m_dirty;
    std::unordered_map<std::uint64_t, CVarEntry*> m_subscriptions;
    // Subscriptions to call. Only DispatchChanges touches them; kept to reuse the memory.
    std::vector<std::uint64_t> m_calls;
    bool m_isDispatching = false; // Dispatch thread only.
    std::uint64_t m_nextId = 1;

    CVarEntry* FindEntry(std::string_view name)
    {
        const auto found = m_entries.find(name);
        return found != m_entries.end() ? &found->second : nullptr;
    }

    // Updates a layer and publishes the effective value if it changes. Requires the lock.
    void Apply(CVarEntry& entry, CVarLayer layer, std::optional<CVarValue> value)
    {
        const CVarValue* changed = entry.SetLayer(layer, std::move(value));
        if (changed == nullptr)
        {
            return;
        }
        entry.GetCVar().StoreValue(*changed);
        if (!entry.m_isDirty)
        {
            entry.m_isDirty = true;
            m_dirty.push_back(&entry);
        }
    }

    CVarSetResult Set(CVarEntry& entry, CVarLayer layer, const CVarValue& value)
    {
        const ICVar& cvar = entry.GetCVar();
        if (!CVarEntry::IsLayerAllowed(cvar.GetFlags(), layer))
        {
            return CVarSetResult::Rejected;
        }
        const float* number = std::get_if<float>(&value);
        if (value.index() != static_cast<std::size_t>(cvar.GetType()) || (number != nullptr && !std::isfinite(*number)))
        {
            return CVarSetResult::InvalidValue;
        }
        Apply(entry, layer, value);
        return entry.GetActiveLayer() > layer ? CVarSetResult::Shadowed : CVarSetResult::Applied;
    }

    // Parses a text assignment for a registered CVar. Empty, with a refusal, if it cannot be used.
    std::optional<CVarValue> Accept(const CVarEntry& entry, CVarLayer layer, std::string_view name,
                                    std::string_view text, std::vector<Refusal>& refusals) const
    {
        const ICVar& cvar = entry.GetCVar();
        const bool isAllowed = CVarEntry::IsLayerAllowed(cvar.GetFlags(), layer);
        std::optional<CVarValue> value = isAllowed ? CVarText::Parse(cvar.GetType(), text) : std::nullopt;
        if (!value)
        {
            refusals.push_back({std::string(name), std::string(text), isAllowed ? kInvalid : kForbidden});
        }
        return value;
    }
};

CVarRegistry& CVarRegistry::Get()
{
    // Leaked on purpose: CVars of any translation unit may be destroyed after every static.
    static CVarRegistry* const instance = new CVarRegistry();
    return *instance;
}

CVarRegistry::CVarRegistry()
    : m_impl(std::make_unique<Impl>())
{
}

CVarRegistry::~CVarRegistry() = default;

const ICVar* CVarRegistry::Find(std::string_view name) const
{
    const std::scoped_lock lock(m_impl->m_mutex);
    const CVarEntry* entry = m_impl->FindEntry(name);
    return entry != nullptr ? &entry->GetCVar() : nullptr;
}

std::vector<const ICVar*> CVarRegistry::GetAll() const
{
    const std::scoped_lock lock(m_impl->m_mutex);
    std::vector<const ICVar*> cvars;
    cvars.reserve(m_impl->m_entries.size());
    for (const auto& [name, entry] : m_impl->m_entries)
    {
        cvars.push_back(&entry.GetCVar());
    }
    return cvars;
}

CVarSetResult CVarRegistry::Set(std::string_view name, const CVarValue& value, CVarLayer layer)
{
    const std::scoped_lock lock(m_impl->m_mutex);
    CVarEntry* entry = m_impl->FindEntry(name);
    return entry != nullptr ? m_impl->Set(*entry, layer, value) : CVarSetResult::NotFound;
}

CVarSetResult CVarRegistry::Set(const ICVar& cvar, const CVarValue& value, CVarLayer layer)
{
    const std::scoped_lock lock(m_impl->m_mutex);
    CVarEntry* entry = m_impl->FindEntry(cvar.GetName());
    // A CVar refused for its duplicated name must not write to the one that holds it.
    if (entry == nullptr || &entry->GetCVar() != &cvar)
    {
        return CVarSetResult::NotFound;
    }
    return m_impl->Set(*entry, layer, value);
}

CVarSetResult CVarRegistry::SetFromText(std::string_view name, std::string_view text, CVarLayer layer)
{
    const std::scoped_lock lock(m_impl->m_mutex);
    CVarEntry* entry = m_impl->FindEntry(name);
    if (entry == nullptr)
    {
        return CVarSetResult::NotFound;
    }
    if (!CVarEntry::IsLayerAllowed(entry->GetCVar().GetFlags(), layer))
    {
        return CVarSetResult::Rejected;
    }
    const std::optional<CVarValue> value = CVarText::Parse(entry->GetCVar().GetType(), text);
    return value ? m_impl->Set(*entry, layer, *value) : CVarSetResult::InvalidValue;
}

CVarSetResult CVarRegistry::Clear(std::string_view name, CVarLayer layer)
{
    const std::scoped_lock lock(m_impl->m_mutex);
    CVarEntry* entry = m_impl->FindEntry(name);
    if (entry == nullptr)
    {
        return CVarSetResult::NotFound;
    }
    if (!CVarEntry::IsLayerAllowed(entry->GetCVar().GetFlags(), layer))
    {
        return CVarSetResult::Rejected;
    }
    m_impl->Apply(*entry, layer, std::nullopt);
    return entry->GetActiveLayer() > layer ? CVarSetResult::Shadowed : CVarSetResult::Applied;
}

std::optional<CVarLayer> CVarRegistry::GetActiveLayer(std::string_view name) const
{
    const std::scoped_lock lock(m_impl->m_mutex);
    const CVarEntry* entry = m_impl->FindEntry(name);
    if (entry == nullptr)
    {
        return std::nullopt;
    }
    return entry->GetActiveLayer();
}

void CVarRegistry::ReplaceLayer(CVarLayer layer, std::span<const CVarAssignment> assignments)
{
    if (layer == CVarLayer::Default)
    {
        REALITY_ASSERT_MSG(layer != CVarLayer::Default, "The Default layer cannot be replaced");
        return;
    }

    std::vector<Refusal> refusals;
    {
        const std::scoped_lock lock(m_impl->m_mutex);
        std::unordered_map<const CVarEntry*, CVarValue> values;
        Impl::PendingLayer pending;
        for (const CVarAssignment& assignment : assignments)
        {
            if (const CVarEntry* entry = m_impl->FindEntry(assignment.m_name))
            {
                if (auto value = m_impl->Accept(*entry, layer, assignment.m_name, assignment.m_value, refusals))
                {
                    values.insert_or_assign(entry, std::move(*value));
                }
            }
            else if (IsValidName(assignment.m_name))
            {
                pending.insert_or_assign(assignment.m_name, assignment.m_value);
            }
            else
            {
                refusals.push_back({assignment.m_name, assignment.m_value, kBadName});
            }
        }

        m_impl->m_pending[static_cast<std::size_t>(layer)] = std::move(pending);
        for (auto& [name, entry] : m_impl->m_entries)
        {
            const auto found = values.find(&entry);
            if (found != values.end())
            {
                m_impl->Apply(entry, layer, std::move(found->second));
            }
            else if (entry.GetLayer(layer))
            {
                m_impl->Apply(entry, layer, std::nullopt);
            }
        }
    }
    LogRefusals(refusals);
}

std::vector<CVarAssignment> CVarRegistry::GetLayer(CVarLayer layer) const
{
    std::vector<CVarAssignment> assignments;
    const std::scoped_lock lock(m_impl->m_mutex);
    for (const auto& [name, entry] : m_impl->m_entries)
    {
        if (const std::optional<CVarValue>& value = entry.GetLayer(layer))
        {
            assignments.push_back({std::string(name), CVarText::Format(*value)});
        }
    }
    for (const auto& [name, value] : m_impl->m_pending[static_cast<std::size_t>(layer)])
    {
        assignments.push_back({name, value});
    }
    std::ranges::sort(assignments, {}, &CVarAssignment::m_name);
    return assignments;
}

CVarSubscription CVarRegistry::Subscribe(const ICVar& cvar, Callback callback)
{
    auto shared = std::make_shared<Callback>(std::move(callback));
    std::uint64_t id = 0;
    {
        const std::scoped_lock lock(m_impl->m_mutex);
        CVarEntry* entry = m_impl->FindEntry(cvar.GetName());
        if (entry != nullptr && &entry->GetCVar() == &cvar)
        {
            id = m_impl->m_nextId++;
            entry->m_subscribers.push_back({id, std::move(shared)});
            m_impl->m_subscriptions.emplace(id, entry);
        }
    }
    if (id == 0)
    {
        REALITY_ASSERT_MSG(id != 0, "Subscribed to a CVar of another registry or refused by it");
        return {};
    }
    return CVarSubscription(*this, id);
}

void CVarRegistry::DispatchChanges()
{
    // A nested call would modify the list being walked.
    if (m_impl->m_isDispatching)
    {
        REALITY_ASSERT_MSG(!m_impl->m_isDispatching, "DispatchChanges called from a callback");
        return;
    }
    m_impl->m_isDispatching = true;
    {
        const std::scoped_lock lock(m_impl->m_mutex);
        for (CVarEntry* entry : m_impl->m_dirty)
        {
            entry->m_isDirty = false;
            if (entry->AcknowledgeChange())
            {
                for (const CVarEntry::Subscriber& subscriber : entry->m_subscribers)
                {
                    m_impl->m_calls.push_back(subscriber.m_id);
                }
            }
        }
        m_impl->m_dirty.clear();
    }

    for (const std::uint64_t id : m_impl->m_calls)
    {
        std::shared_ptr<Callback> callback;
        const ICVar* cvar = nullptr;
        {
            // Looked up one by one: an earlier callback may have removed this subscription.
            const std::scoped_lock lock(m_impl->m_mutex);
            const auto found = m_impl->m_subscriptions.find(id);
            if (found == m_impl->m_subscriptions.end())
            {
                continue;
            }
            const CVarEntry& entry = *found->second;
            const auto subscriber = std::ranges::find(entry.m_subscribers, id, &CVarEntry::Subscriber::m_id);
            callback = subscriber->m_callback;
            cvar = &entry.GetCVar();
        }
        (*callback)(*cvar);
    }

    m_impl->m_calls.clear();
    m_impl->m_isDispatching = false;
}

void CVarRegistry::Register(ICVar& cvar)
{
    const std::string_view name = cvar.GetName();
    if (!IsValidName(name))
    {
        REALITY_ASSERT_MSG(IsValidName(name), "Malformed CVar name");
        return;
    }

    std::vector<Refusal> refusals;
    bool isDuplicated = false;
    {
        const std::scoped_lock lock(m_impl->m_mutex);
        const std::size_t count = m_impl->m_entries.size() + 1;
        if (m_impl->m_dirty.capacity() < count)
        {
            m_impl->m_dirty.reserve(count * 2);
        }

        const auto [position, isNew] = m_impl->m_entries.try_emplace(name, cvar);
        isDuplicated = !isNew;
        if (isNew)
        {
            CVarEntry& entry = position->second;
            for (std::size_t i = 0; i < CVarEntry::kLayerCount; ++i)
            {
                Impl::PendingLayer& pending = m_impl->m_pending[i];
                const auto found = pending.find(name);
                if (found == pending.end())
                {
                    continue;
                }
                const auto layer = static_cast<CVarLayer>(i);
                if (auto value = m_impl->Accept(entry, layer, name, found->second, refusals))
                {
                    if (const CVarValue* changed = entry.SetLayer(layer, std::move(value)))
                    {
                        cvar.StoreValue(*changed);
                    }
                }
                pending.erase(found);
            }
            // The value at registration is not a change to notify.
            entry.AcknowledgeChange();
        }
    }
    if (isDuplicated)
    {
        REALITY_ASSERT_MSG(!isDuplicated, "Duplicated CVar name");
    }
    LogRefusals(refusals);
}

void CVarRegistry::Unregister(ICVar& cvar) noexcept
{
    // Destroyed after unlocking: what a callback captured may use the registry.
    std::vector<CVarEntry::Subscriber> subscribers;
    const std::scoped_lock lock(m_impl->m_mutex);
    const auto found = m_impl->m_entries.find(cvar.GetName());
    if (found == m_impl->m_entries.end() || &found->second.GetCVar() != &cvar)
    {
        return;
    }
    subscribers.swap(found->second.m_subscribers);
    for (const CVarEntry::Subscriber& subscriber : subscribers)
    {
        m_impl->m_subscriptions.erase(subscriber.m_id);
    }
    std::erase(m_impl->m_dirty, &found->second);
    // The values between Default and Runtime wait for the name again. Allocation failure here is
    // fatal, as this function cannot report it.
    for (std::size_t i = static_cast<std::size_t>(CVarLayer::Project); i < static_cast<std::size_t>(CVarLayer::Runtime);
         ++i)
    {
        if (const std::optional<CVarValue>& value = found->second.GetLayer(static_cast<CVarLayer>(i)))
        {
            m_impl->m_pending[i].insert_or_assign(std::string(found->first), CVarText::Format(*value));
        }
    }
    m_impl->m_entries.erase(found);
}

void CVarRegistry::Unsubscribe(std::uint64_t id) noexcept
{
    // Destroyed after unlocking: what the callback captured may use the registry.
    std::shared_ptr<Callback> callback;
    const std::scoped_lock lock(m_impl->m_mutex);
    const auto found = m_impl->m_subscriptions.find(id);
    if (found == m_impl->m_subscriptions.end())
    {
        return;
    }
    std::vector<CVarEntry::Subscriber>& subscribers = found->second->m_subscribers;
    const auto subscriber = std::ranges::find(subscribers, id, &CVarEntry::Subscriber::m_id);
    callback = std::move(subscriber->m_callback);
    subscribers.erase(subscriber);
    m_impl->m_subscriptions.erase(found);
}

} // namespace reality::core
