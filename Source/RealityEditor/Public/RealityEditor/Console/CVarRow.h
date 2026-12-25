#pragma once

#include <string>

namespace reality::core
{
class ICVar;
}

namespace reality::editor
{

// A CVar as CVarPanel lists it. See CVarList.
struct CVarRow
{
    const core::ICVar* cvar = nullptr; // Never null in a row of CVarList.
    std::string name{}; // "r.Shadows.CSM.Resolution".
    std::string category{}; // "Rendering / Shadows".
    std::string label{}; // "CSM Resolution".
};

} // namespace reality::editor
