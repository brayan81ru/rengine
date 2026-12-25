#include <RealityEditor/Project/ProjectTemplates.h>

#include <RealityCore/Config/IniDocument.h>
#include "EditorLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/ProjectFile.h>

#include <algorithm>
#include <charconv>
#include <system_error>
#include <utility>

namespace reality::editor
{
std::vector<ProjectTemplate> ProjectTemplates::Find(const std::filesystem::path& directory)
{
    std::vector<ProjectTemplate> templates;
    std::error_code error;
    for (std::filesystem::directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
    {
        const std::filesystem::path& folder = it->path();
        std::error_code type;
        if (!it->is_directory(type))
        {
            continue;
        }
        const auto text = core::FileSystem::ReadText(folder / std::string(kFileName));
        const auto project = core::FileSystem::ReadText(folder / std::string(core::ProjectFile::kFileName));
        std::string reason;
        const core::IniDocument document = core::IniDocument::Parse(text ? *text : std::string());
        ProjectTemplate entry;
        entry.m_directory = folder;
        entry.m_name = document.Find("Template", "Name").value_or(std::string());
        entry.m_description = document.Find("Template", "Description").value_or(std::string());
        const std::string order = document.Find("Template", "Order").value_or(std::string());
        std::int32_t value = 0;
        if (std::from_chars(order.data(), order.data() + order.size(), value).ec == std::errc())
        {
            entry.m_order = value;
        }
        if (entry.m_name.empty() || !project || !core::ProjectFile::Read(*project, reason))
        {
            REALITY_LOG(LogEditor, Warning, "Not a template: {}", core::Paths::ToUtf8(folder).value_or("?"));
            continue;
        }
        templates.push_back(std::move(entry));
    }
    std::ranges::sort(templates, [](const ProjectTemplate& left, const ProjectTemplate& right) {
        return std::pair(left.m_order, left.m_name) < std::pair(right.m_order, right.m_name);
    });
    return templates;
}

} // namespace reality::editor
