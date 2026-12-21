#include <RealityCore/Config/ScalabilityController.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>

namespace reality::core
{
namespace
{

constexpr const char* kProfileCVarName = "sys.Scalability.Profile";

// In the order of ScalabilityProfile.
constexpr std::array<std::string_view, ScalabilityController::kProfileCount> kNames = {"Low", "Medium", "High",
                                                                                     "Epic", "Cinematic"};

} // namespace

ScalabilityController::ScalabilityController(CVarRegistry& registry, const IniDocument& profiles)
    : m_registry(registry)
    , m_profileCVar(kProfileCVarName, std::string(GetName(ScalabilityProfile::High)),
                    "Quality preset: Low, Medium, High, Epic or Cinematic.", CVarFlags::None, registry)
{
    for (std::size_t i = 0; i < kProfileCount; ++i)
    {
        if (!profiles.HasSection(kNames[i]))
        {
            REALITY_LOG(LogCore, Warning, "Missing scalability profile [{}]", kNames[i]);
        }
        for (IniDocument::Entry& entry : profiles.GetEntries(kNames[i]))
        {
            // A profile that selected another one would never settle.
            if (entry.first == kProfileCVarName)
            {
                REALITY_LOG(LogCore, Warning, "Ignored {} inside profile [{}]", kProfileCVarName, kNames[i]);
                continue;
            }
            m_assignments[i].push_back({std::move(entry.first), std::move(entry.second)});
        }
    }
    m_subscription = registry.Subscribe(m_profileCVar, [this](const ICVar&) { ApplyCurrent(); });
    ApplyCurrent();
}

CVarSetResult ScalabilityController::SetProfile(ScalabilityProfile profile)
{
    const std::string_view name = GetName(profile);
    if (name.empty())
    {
        return CVarSetResult::InvalidValue;
    }
    const CVarSetResult result = m_profileCVar.Set(std::string(name), CVarLayer::User);
    // NotFound: the CVar was refused, so the name belongs to someone else.
    if (result != CVarSetResult::Applied && result != CVarSetResult::Shadowed)
    {
        return result;
    }
    m_registry.Clear(kProfileCVarName, CVarLayer::Runtime);
    ApplyCurrent();
    return m_registry.GetActiveLayer(kProfileCVarName) > CVarLayer::User ? CVarSetResult::Shadowed
                                                                         : CVarSetResult::Applied;
}

std::string_view ScalabilityController::GetName(ScalabilityProfile profile) noexcept
{
    const auto index = static_cast<std::size_t>(profile);
    return index < kNames.size() ? kNames[index] : std::string_view();
}

std::optional<ScalabilityProfile> ScalabilityController::FindByName(std::string_view name) noexcept
{
    for (std::size_t i = 0; i < kNames.size(); ++i)
    {
        if (kNames[i] == name)
        {
            return static_cast<ScalabilityProfile>(i);
        }
    }
    return std::nullopt;
}

void ScalabilityController::ApplyCurrent()
{
    const std::string name = m_profileCVar.Get();
    if (const std::optional<ScalabilityProfile> profile = FindByName(name))
    {
        m_profile = *profile;
    }
    else
    {
        REALITY_LOG(LogCore, Warning, "Unknown scalability profile '{}'", name);
    }
    m_registry.ReplaceLayer(CVarLayer::Scalability, m_assignments[static_cast<std::size_t>(m_profile)]);
}

} // namespace reality::core
