#pragma once

#include <RealityEditor/Project/RenderChoice.h>
#include <RealityEditor/Project/RenderNeed.h>

#include <span>
#include <string_view>

namespace reality::editor
{

// A r.* CVar as the project settings show it. Its help, limits and unit are not here: they are those of its definition
// (core::ICVar and core::CVarRange), so that the CVar panel shows the same ones.
struct RenderSetting
{
    std::string_view m_cvar{}; // "r.Shadows.CSM.Resolution".
    const char* m_label = ""; // "Resolution".
    RenderNeed m_need = RenderNeed::None;
    std::span<const RenderChoice> m_choices{}; // Empty: the field of its type. Of a static table.
};

} // namespace reality::editor
