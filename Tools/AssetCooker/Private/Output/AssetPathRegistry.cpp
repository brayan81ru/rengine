#include <Output/AssetPathRegistry.h>

#include <Output/LogicalPath.h>

#include <RealityCore/Formats/AssetId.h>

namespace reality::cooker
{

bool AssetPathRegistry::Add(std::string_view path, CookReport& report)
{
    const std::string text(path);
    if (!LogicalPath::IsValid(path))
    {
        report.AddError("\"" + text + "\" is not a valid asset path: only printable ASCII without \\ : * ? \" < > |, "
                        "and no component empty, ending in a dot or a space, or named as a Windows device");
        return false;
    }
    const std::string lower = LogicalPath::ToLower(path);
    if (const auto found = m_files.find(lower); found != m_files.end())
    {
        report.AddError(found->second == text
                            ? "two assets would be written to \"" + text + "\""
                            : "\"" + text + "\" and \"" + found->second + "\" differ only in case");
        return false;
    }
    if (m_directories.contains(lower))
    {
        report.AddError("\"" + text + "\" is both a file and a directory");
        return false;
    }
    for (std::size_t slash = text.find('/'); slash != std::string::npos; slash = text.find('/', slash + 1))
    {
        const std::string directory = text.substr(0, slash);
        const std::string lowerDirectory = lower.substr(0, slash);
        if (m_files.contains(lowerDirectory))
        {
            report.AddError("\"" + directory + "\" is both a file and a directory");
            return false;
        }
        const auto [found, inserted] = m_directories.emplace(lowerDirectory, directory);
        if (!inserted && found->second != directory)
        {
            report.AddError("the directories \"" + directory + "\" and \"" + found->second + "\" differ only in case");
            return false;
        }
    }
    const std::uint64_t id = core::AssetId::FromPath(path).m_value;
    if (id == 0 || !m_ids.insert(id).second)
    {
        report.AddError("the id of \"" + text + "\" is zero or that of another asset: rename it");
        return false;
    }
    m_files.emplace(lower, text);
    return true;
}

} // namespace reality::cooker
