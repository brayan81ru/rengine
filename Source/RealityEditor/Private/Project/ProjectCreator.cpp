#include <RealityEditor/Project/ProjectCreator.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/ProjectFile.h>

#include <system_error>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;

constexpr const char* kIgnored = "# Regenerable or of each user, never in version control.\n"
                                 "Library/\n"
                                 "UserSettings/\n"
                                 "Builds/\n";

fs::path Target(const ProjectCreateDesc& desc)
{
    return desc.m_parent / core::Paths::FromUtf8(desc.m_name).value_or(fs::path());
}

// Empty, or why it could not.
std::string Fill(const ProjectCreateDesc& desc, const fs::path& folder)
{
    std::error_code error;
    for (const char* const part : {"Assets", "ProjectSettings"})
    {
        const fs::path source = desc.m_template / part;
        fs::create_directories(folder / part, error);
        if (fs::exists(source, error))
        {
            fs::copy(source, folder / part, fs::copy_options::recursive, error);
        }
        if (error)
        {
            return "The template cannot be copied: " + error.message();
        }
    }
    core::ProjectDescriptor descriptor;
    descriptor.m_name = desc.m_name;
    descriptor.m_engineVersion = desc.m_engineVersion;
    const fs::path project = folder / std::string(core::ProjectFile::kFileName);
    if (!core::FileSystem::WriteText(project, core::ProjectFile::Write(descriptor))
        || !core::FileSystem::WriteText(folder / ".gitignore", kIgnored))
    {
        return "The files of the project cannot be written.";
    }
    return {};
}

} // namespace

std::string ProjectCreator::Validate(const ProjectCreateDesc& desc)
{
    if (!core::ProjectFile::IsValidName(desc.m_name))
    {
        return "Write a name that can be a folder: without \\ / : * ? \" < > |, nor a space or a point at the ends.";
    }
    std::error_code error;
    if (desc.m_parent.empty() || !fs::is_directory(desc.m_parent, error))
    {
        return "The parent folder does not exist.";
    }
    const fs::path target = Target(desc);
    if (fs::exists(target, error) && (!fs::is_directory(target, error) || !fs::is_empty(target, error)))
    {
        return "The target folder already exists and is not empty.";
    }
    if (desc.m_template.empty()
        || !fs::is_regular_file(desc.m_template / std::string(core::ProjectFile::kFileName), error))
    {
        return "Choose a template.";
    }
    return {};
}

std::optional<core::ProjectLayout> ProjectCreator::Create(const ProjectCreateDesc& desc, std::string& error)
{
    error = Validate(desc);
    if (!error.empty())
    {
        return std::nullopt;
    }
    const fs::path target = Target(desc);
    fs::path working = target;
    working += ".creating";
    std::error_code status;
    if (fs::exists(working, status))
    {
        error = "The folder " + core::Paths::ToUtf8(working).value_or("?") + " is in the way.";
        return std::nullopt;
    }
    error = Fill(desc, working);
    if (error.empty())
    {
        fs::remove(target, status); // Only an empty one: see Validate.
        fs::rename(working, target, status);
        if (status)
        {
            error = "The project cannot be moved into place: " + status.message();
        }
    }
    if (!error.empty())
    {
        fs::remove_all(working, status);
        return std::nullopt;
    }
    return core::ProjectLayout(target);
}

} // namespace reality::editor
