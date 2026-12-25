#include <RealityEditor/Project/ProjectUserStateFile.h>

#include <RealityCore/Config/IniDocument.h>

#include <charconv>

namespace reality::editor
{
namespace
{

constexpr std::string_view kSection = "Editor";

} // namespace

ProjectUserState ProjectUserStateFile::Read(std::string_view text)
{
    const core::IniDocument document = core::IniDocument::Parse(text);
    ProjectUserState state;
    state.m_lastScene = document.Find(kSection, "LastScene").value_or(std::string());
    state.m_cookProfile = document.Find(kSection, "CookProfile").value_or(std::string());
    const std::string width = document.Find(kSection, "DocumentDetailsWidth").value_or(std::string());
    std::int32_t value = 0;
    if (std::from_chars(width.data(), width.data() + width.size(), value).ec == std::errc() && value > 0)
    {
        state.m_documentDetailsWidth = value;
    }
    return state;
}

std::string ProjectUserStateFile::Write(const ProjectUserState& state)
{
    core::IniDocument document;
    document.Set(kSection, "LastScene", state.m_lastScene);
    document.Set(kSection, "CookProfile", state.m_cookProfile);
    if (state.m_documentDetailsWidth > 0)
    {
        document.Set(kSection, "DocumentDetailsWidth", std::to_string(state.m_documentDetailsWidth));
    }
    return document.ToText();
}

} // namespace reality::editor
