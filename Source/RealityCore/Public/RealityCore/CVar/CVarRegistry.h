#pragma once

#include <RealityCore/CVar/CVarAssignment.h>
#include <RealityCore/CVar/CVarLayer.h>
#include <RealityCore/CVar/CVarSetResult.h>
#include <RealityCore/CVar/CVarSubscription.h>
#include <RealityCore/CVar/CVarValue.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace reality::core
{

class ICVar;

// Index of every CVar, with their values per layer and the change notifications.
//
// Ownership: does not own the CVars; they register and unregister themselves.
// Lifetime: Get returns an instance that is never destroyed. Tests may create their own, which must
// outlive its CVars and subscriptions.
// Threads: every function is safe from any thread, except Subscribe and DispatchChanges, which
// belong to one thread: the Game Thread in the engine. No callback runs with the registry locked.
//
// Names are case-sensitive.
class CVarRegistry
{
public:
    // Must not throw.
    using Callback = std::function<void(const ICVar& cvar)>;

    static CVarRegistry& Get();

    CVarRegistry();
    ~CVarRegistry();

    CVarRegistry(const CVarRegistry&) = delete;
    CVarRegistry& operator=(const CVarRegistry&) = delete;

    // nullptr if there is none. The pointer is valid while the CVar exists.
    const ICVar* Find(std::string_view name) const;

    // Sorted by name.
    std::vector<const ICVar*> GetAll() const;

    // Readers see the new value at once; callbacks run in the next DispatchChanges.
    CVarSetResult Set(std::string_view name, const CVarValue& value, CVarLayer layer);
    CVarSetResult SetFromText(std::string_view name, std::string_view text, CVarLayer layer);

    // Removes the value of a layer, if any.
    CVarSetResult Clear(std::string_view name, CVarLayer layer);

    // Layer that provides the effective value. Empty result if there is no such CVar.
    std::optional<CVarLayer> GetActiveLayer(std::string_view name) const;

    // Makes the layer contain exactly these values: sets them and clears the others. Each effective
    // value changes at most once, without exposing intermediate ones. If a name is repeated, the
    // last one wins. Invalid and rejected entries are logged and skipped.
    // Unknown names are kept, and applied if a CVar with that name is registered later.
    // The Default layer asserts.
    void ReplaceLayer(CVarLayer layer, std::span<const CVarAssignment> assignments);

    // Contents of a layer, unknown names included, sorted by name.
    std::vector<CVarAssignment> GetLayer(CVarLayer layer) const;

    // The callback runs only inside DispatchChanges. It receives the CVar and reads the value.
    [[nodiscard]] CVarSubscription Subscribe(const ICVar& cvar, Callback callback);

    // Calls, once per subscription, the callbacks of each CVar whose effective value differs from
    // the one at the previous dispatch (or at registration). Several sets in between count as one
    // change, and none if the value ends where it was. Called once per frame.
    // Callbacks may set CVars, notified in the next call, and create or destroy subscriptions.
    // They must not call DispatchChanges: it asserts and does nothing.
    void DispatchChanges();

private:
    template <CVarValueType T>
    friend class CVar;
    friend class CVarSubscription;

    // Set for CVar<T>::Set: NotFound if this object is not the one registered under its name.
    CVarSetResult Set(const ICVar& cvar, const CVarValue& value, CVarLayer layer);

    // Applies the values that were waiting for this name. A duplicated or malformed name asserts
    // and is not registered. Valid: dot-separated parts of ASCII letters, digits and '_'.
    void Register(ICVar& cvar);

    // Its Project, Scalability, User and CommandLine values go back to waiting for the name, as if
    // it had not been registered yet; the Runtime value and pending notifications are dropped.
    // Ignored if it is not registered.
    void Unregister(ICVar& cvar) noexcept;

    void Unsubscribe(std::uint64_t id) noexcept;

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
