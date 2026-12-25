#include <RealityEditor/Project/StartupCVars.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>

namespace reality::editor
{

StartupCVars::StartupCVars(const core::CVarRegistry& cvars)
    : m_cvars(cvars)
{
    for (const core::ICVar* const cvar : cvars.GetAll())
    {
        if (core::HasFlag(cvar->GetFlags(), core::CVarFlags::StartupOnly))
        {
            m_values.emplace(std::string(cvar->GetName()), cvar->GetValue());
        }
    }
}

std::vector<std::string> StartupCVars::GetChanged() const
{
    std::vector<std::string> changed;
    for (const auto& [name, value] : m_values)
    {
        if (const core::ICVar* const cvar = m_cvars.Find(name); cvar != nullptr && cvar->GetValue() != value)
        {
            changed.push_back(name);
        }
    }
    return changed;
}

} // namespace reality::editor
