#include <RealityEditor/Project/RecentProjects.h>

#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <charconv>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

// As the platform compares them for what exists; by its text for what is missing.
bool IsSameRoot(const std::filesystem::path& left, const std::filesystem::path& right)
{
    std::error_code error;
    const bool isSame = std::filesystem::equivalent(left, right, error);
    return error ? left.lexically_normal() == right.lexically_normal() : isSame;
}

} // namespace

RecentProjects RecentProjects::Read(std::string_view text)
{
    const core::IniDocument document = core::IniDocument::Parse(text);
    RecentProjects recent;
    for (std::size_t i = 0; i < kMaxCount; ++i)
    {
        const std::string section = "Project." + std::to_string(i);
        const auto root = core::Paths::FromUtf8(document.Find(section, "Root").value_or(std::string()));
        if (!root || root->empty())
        {
            continue;
        }
        RecentProject project;
        project.m_root = *root;
        project.m_library = core::Paths::FromUtf8(document.Find(section, "Library").value_or(std::string()))
                                .value_or(std::filesystem::path());
        project.m_name = document.Find(section, "Name").value_or(std::string());
        const std::string opened = document.Find(section, "OpenedAt").value_or(std::string());
        std::int64_t seconds = 0;
        if (std::from_chars(opened.data(), opened.data() + opened.size(), seconds).ec == std::errc())
        {
            project.m_openedAt = seconds;
        }
        recent.m_projects.push_back(std::move(project));
    }
    return recent;
}

std::string RecentProjects::Write() const
{
    core::IniDocument document;
    for (std::size_t i = 0; i < m_projects.size(); ++i)
    {
        const RecentProject& project = m_projects[i];
        const std::string section = "Project." + std::to_string(i);
        document.Set(section, "Root", core::Paths::ToUtf8(project.m_root).value_or(std::string()));
        document.Set(section, "Library", core::Paths::ToUtf8(project.m_library).value_or(std::string()));
        document.Set(section, "Name", project.m_name);
        document.Set(section, "OpenedAt", std::to_string(project.m_openedAt));
    }
    return document.ToText();
}

void RecentProjects::Add(RecentProject project)
{
    Remove(project.m_root);
    m_projects.insert(m_projects.begin(), std::move(project));
    if (m_projects.size() > kMaxCount)
    {
        m_projects.resize(kMaxCount);
    }
}

void RecentProjects::Remove(const std::filesystem::path& root)
{
    // A copy: root may be that of a project of the list.
    const std::filesystem::path removed = root;
    std::erase_if(m_projects,
                  [&removed](const RecentProject& project) { return IsSameRoot(project.m_root, removed); });
}

} // namespace reality::editor
