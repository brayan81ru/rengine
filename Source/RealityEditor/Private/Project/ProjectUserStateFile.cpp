#include <RealityEditor/Project/ProjectUserStateFile.h>

#include <RealityCore/Config/IniDocument.h>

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
    return state;
}

std::string ProjectUserStateFile::Write(const ProjectUserState& state)
{
    core::IniDocument document;
    document.Set(kSection, "LastScene", state.m_lastScene);
    document.Set(kSection, "CookProfile", state.m_cookProfile);
    return document.ToText();
}

} // namespace reality::editor
