#pragma once

#include <RealityCore/CVar/CVarValue.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

// The values with which the editor started of the CVars that are only read then (CVarFlags::StartupOnly), to know which
// changes need a restart.
//
// Lifetime: the registry must outlive it. Threads: the Game Thread.
class StartupCVars
{
public:
    // After the ConfigSession and before any setting can be changed.
    explicit StartupCVars(const core::CVarRegistry& cvars);

    // Those whose effective value is another one now, sorted. Changing it back removes it from here.
    std::vector<std::string> GetChanged() const;

private:
    const core::CVarRegistry& m_cvars;
    std::map<std::string, core::CVarValue, std::less<>> m_values;
};

} // namespace reality::editor
