#include "Outline/OutlineSettings.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Math/ColorText.h>

#include <algorithm>
#include <optional>
#include <string>

namespace reality::renderer
{
namespace
{

constexpr const char* kDefaultColor = "#FFA000FF";
constexpr const char* kDefaultOccludedColor = "#FFA00060";

core::CVar<float> CVarThickness("r.Outline.Thickness", 3.0f,
                                "Pixels of the outline of what is selected, from 0 to 64. 0 disables it.");
core::CVar<std::string> CVarColor("r.Outline.Color", kDefaultColor,
                                  "Of the outline where the object is visible: #RRGGBB or #RRGGBBAA.");
core::CVar<std::string> CVarOccludedColor("r.Outline.OccludedColor", kDefaultOccludedColor,
                                          "Of the outline where something hides the object: #RRGGBB or #RRGGBBAA.");

glm::vec4 GetColor(const core::CVar<std::string>& variable, const char* defaultColor)
{
    const std::optional<glm::vec4> color = core::ColorText::Parse(variable.Get());
    return color ? *color : core::ColorText::Parse(defaultColor).value_or(glm::vec4(1.0f));
}

} // namespace

OutlineSettings OutlineSettings::FromCVars()
{
    OutlineSettings settings;
    settings.thickness = std::clamp(CVarThickness.Get(), 0.0f, kMaxThickness);
    settings.color = GetColor(CVarColor, kDefaultColor);
    settings.occludedColor = GetColor(CVarOccludedColor, kDefaultOccludedColor);
    return settings;
}

std::uint32_t OutlineSettings::GetJumpPassCount() const noexcept
{
    if (!(thickness > 0.0f))
    {
        return 0;
    }
    std::uint32_t count = 0;
    while (static_cast<float>(1u << count) < thickness + 2.0f)
    {
        ++count;
    }
    return count + 1;
}

} // namespace reality::renderer
