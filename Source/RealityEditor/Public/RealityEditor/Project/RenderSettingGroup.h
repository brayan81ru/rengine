#pragma once

#include <RealityEditor/Project/RenderSetting.h>

#include <span>

namespace reality::editor
{

// The settings of a feature, together and in the order in which they are shown.
struct RenderSettingGroup
{
    const char* m_name = ""; // "Sun Shadows".
    std::span<const RenderSetting> m_settings{};
    std::span<const RenderSetting> m_advanced{}; // Folded at the end: what is rarely touched. May be empty.
};

} // namespace reality::editor
