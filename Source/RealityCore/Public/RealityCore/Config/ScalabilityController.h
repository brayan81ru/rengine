#pragma once

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarAssignment.h>
#include <RealityCore/CVar/CVarSetResult.h>
#include <RealityCore/CVar/CVarSubscription.h>
#include <RealityCore/Config/ScalabilityProfile.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{

class CVarRegistry;
class IniDocument;

// Fills the Scalability layer with the values of the profile named by the CVar
// "sys.Scalability.Profile", which it defines, and refills it when that CVar changes.
//
// The document has one section per profile: [Low] [Medium] [High] [Epic] [Cinematic]. Each one is
// complete by itself: a CVar missing in it falls back to the Project or Default value, never to
// the previous profile. A missing section is logged and behaves as empty.
//
// Ownership: copies the profiles, so the document may be discarded. The application owns it.
// Lifetime: one per registry, which must outlive it. The destructor leaves the layer as it is, and
// the chosen profile stays in the registry to be saved.
// Threads: belongs to the thread that calls CVarRegistry::DispatchChanges.
class ScalabilityController
{
public:
    static constexpr std::size_t kProfileCount = 5;

    // Applies the current profile. Load the ini files first to start directly with the saved one.
    ScalabilityController(CVarRegistry& registry, const IniDocument& profiles);

    ScalabilityController(const ScalabilityController&) = delete;
    ScalabilityController& operator=(const ScalabilityController&) = delete;

    // Profile applied last. If the CVar holds an unknown name, it is logged and this one stays.
    ScalabilityProfile GetProfile() const noexcept { return m_profile; }

    // Sets the CVar in the User layer, to be saved, then clears its Runtime layer and applies the
    // effective profile at once. Shadowed if the command line, which is never cleared, decides it.
    // InvalidValue, changing nothing, if profile is not one of the enumerators.
    CVarSetResult SetProfile(ScalabilityProfile profile);

    // "Low", "Medium", "High", "Epic" and "Cinematic".
    static std::string_view GetName(ScalabilityProfile profile) noexcept;
    static std::optional<ScalabilityProfile> FindByName(std::string_view name) noexcept;

private:
    void ApplyCurrent();

    CVarRegistry& m_registry;
    std::array<std::vector<CVarAssignment>, kProfileCount> m_assignments;
    ScalabilityProfile m_profile = ScalabilityProfile::High;
    CVar<std::string> m_profileCVar;
    CVarSubscription m_subscription;
};

} // namespace reality::core
