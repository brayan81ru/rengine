#include <Project/DeployedConfig.h>

#include <RealityCore/Config/IniDocument.h>

#include <algorithm>
#include <array>

namespace reality::cooker
{

namespace
{

constexpr std::string_view kSection = "CVars";
constexpr std::string_view kStartupScene = "sys.Project.StartupScene";

bool IsForDevelopment(std::string_view name) noexcept
{
    constexpr std::array<std::string_view, 4> kPrefixes{"sys.Editor.", "sys.Cooker.", "sys.Player.", "sys.Capture."};
    return name == "r.Pipelines.RecordFile" ||
           std::ranges::any_of(kPrefixes, [name](std::string_view prefix) { return name.starts_with(prefix); });
}

} // namespace

std::string DeployedConfig::Make(std::string_view projectConfig)
{
    core::IniDocument deployed = core::IniDocument::Parse({});
    for (const core::IniDocument::Entry& entry : core::IniDocument::Parse(projectConfig).GetEntries(kSection))
    {
        if (!IsForDevelopment(entry.first))
        {
            deployed.Set(kSection, entry.first, entry.second);
        }
    }
    return deployed.ToText();
}

std::string DeployedConfig::GetStartupScene(std::string_view projectConfig)
{
    return core::IniDocument::Parse(projectConfig).Find(kSection, kStartupScene).value_or(std::string());
}

} // namespace reality::cooker
