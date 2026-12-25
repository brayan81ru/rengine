#include <RealityRenderer/Startup/StartupScreenStyle.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Math/ColorText.h>

#include <algorithm>
#include <string>

namespace reality::renderer
{
namespace
{

constexpr const char* kDefaultBackgroundColor = "#0E0F12";
constexpr const char* kDefaultTrackColor = "#2A2D34";
constexpr const char* kDefaultBarColor = "#E6E8EC";
constexpr StartupScreenStyle kDefault;

core::CVar<std::string> CVarBackgroundColor("r.StartupScreen.BackgroundColor", kDefaultBackgroundColor,
                                            "Of the screen with the progress of the start: #RRGGBB.");
core::CVar<std::string> CVarTrackColor("r.StartupScreen.TrackColor", kDefaultTrackColor,
                                       "Of the part of the progress bar that is missing: #RRGGBB or #RRGGBBAA.");
core::CVar<std::string> CVarBarColor("r.StartupScreen.BarColor", kDefaultBarColor,
                                     "Of the progress bar: #RRGGBB or #RRGGBBAA.");
core::CVar<float> CVarBarWidth("r.StartupScreen.BarWidth", kDefault.barWidth,
                               "Of the progress bar, as a fraction of the width of the window.");
core::CVar<float> CVarBarHeight("r.StartupScreen.BarHeight", kDefault.barHeight,
                                "Of the progress bar, as a fraction of the height of the window.");
core::CVar<float> CVarBarPosition("r.StartupScreen.BarPosition", kDefault.barPosition,
                                  "Center of the progress bar, from 0, the top of the window, to 1.");
core::CVar<float> CVarLogoHeight("r.StartupScreen.LogoHeight", kDefault.logoHeight,
                                 "Of the logo of the start, as a fraction of the height of the window.");
core::CVar<float> CVarLogoPosition("r.StartupScreen.LogoPosition", kDefault.logoPosition,
                                   "Center of the logo of the start, from 0, the top of the window, to 1.");

glm::vec4 GetColor(const core::CVar<std::string>& variable, const char* defaultColor)
{
    const auto color = core::ColorText::Parse(variable.Get());
    return color ? *color : core::ColorText::Parse(defaultColor).value_or(glm::vec4(1.0f));
}

float GetFraction(const core::CVar<float>& variable)
{
    return std::clamp(variable.Get(), 0.0f, 1.0f);
}

} // namespace

StartupScreenStyle StartupScreenStyle::FromCVars()
{
    StartupScreenStyle style;
    style.backgroundColor = GetColor(CVarBackgroundColor, kDefaultBackgroundColor);
    style.trackColor = GetColor(CVarTrackColor, kDefaultTrackColor);
    style.barColor = GetColor(CVarBarColor, kDefaultBarColor);
    style.barWidth = GetFraction(CVarBarWidth);
    style.barHeight = GetFraction(CVarBarHeight);
    style.barPosition = GetFraction(CVarBarPosition);
    style.logoHeight = GetFraction(CVarLogoHeight);
    style.logoPosition = GetFraction(CVarLogoPosition);
    return style;
}

} // namespace reality::renderer
