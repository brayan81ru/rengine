#pragma once

#include <memory>
#include <vector>

namespace reality::core
{

class CVarRegistry;

// Exposes the threshold of every log category as the string CVar "sys.Log.<Category>.Level", with
// the values "Trace", "Debug", "Info", "Warning", "Error", "Fatal" and "Off". The default is the
// level the category has on construction. Values set before, such as those loaded from .ini files,
// apply at once; later changes apply in CVarRegistry::DispatchChanges.
//
// Ownership: owns the CVars. The application creates one, after static initialization so that
// every category is already listed.
// Lifetime: one per registry, which must outlive it.
// Threads: belongs to the thread that calls CVarRegistry::DispatchChanges.
class LogCategoryCVars
{
public:
    explicit LogCategoryCVars(CVarRegistry& registry);
    ~LogCategoryCVars();

    LogCategoryCVars(const LogCategoryCVars&) = delete;
    LogCategoryCVars& operator=(const LogCategoryCVars&) = delete;

private:
    struct Binding;

    std::vector<std::unique_ptr<Binding>> m_bindings;
};

} // namespace reality::core
