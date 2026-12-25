#include <Project/GameFolderWriter.h>

#include <Cook/CookReport.h>
#include <Project/DeployedConfig.h>

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Assets/ManifestView.h>
#include <RealityCore/Assets/PipelineSetView.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/GameContentLocator.h>
#include <RealityCore/Project/ProjectFile.h>

#include <system_error>

namespace reality::cooker
{

namespace
{

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxTextBytes = 4 * 1024 * 1024;
constexpr std::uintmax_t kMaxTableBytes = 256 * 1024 * 1024; // The manifest and the pipeline set.

std::optional<std::string> ReadSettings(const fs::path& file)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    return !error && size <= kMaxTextBytes ? core::FileSystem::ReadText(file) : std::nullopt;
}

core::AssetBuffer ReadTable(const fs::path& file)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    if (error || size == 0 || size > kMaxTableBytes)
    {
        return {};
    }
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(static_cast<std::size_t>(size));
    if (!buffer.IsEmpty() && !core::FileSystem::ReadExact(file, buffer.GetBytes()))
    {
        return {};
    }
    return buffer;
}

} // namespace

bool GameFolderWriter::Write(const core::ProjectLayout& project, const fs::path& cooked, const fs::path& folder,
                             std::vector<std::string>& files, CookReport& report)
{
    report.SetContext({});
    const auto fail = [&report](const std::string& message) {
        report.AddError(message);
        return false;
    };
    std::error_code error;
    if (fs::exists(folder, error) || !core::FileSystem::CreateDirectories(folder / "ProjectSettings"))
    {
        return fail("cannot create the folder of the game content");
    }
    const auto write = [&](const std::string& name, std::string_view text) {
        const auto relative = core::Paths::FromUtf8(name);
        if (!relative || !core::FileSystem::WriteText(folder / *relative, text))
        {
            return fail("cannot write \"" + name + "\" of the game");
        }
        files.push_back(name);
        return true;
    };
    const auto copy = [&](const fs::path& source, const std::string& name) {
        const auto relative = core::Paths::FromUtf8(name);
        if (!relative || !core::FileSystem::CreateDirectories((folder / *relative).parent_path()) ||
            !fs::copy_file(source, folder / *relative, error))
        {
            return fail("cannot copy \"" + name + "\" into the game");
        }
        files.push_back(name);
        return true;
    };

    const auto projectText = ReadSettings(project.GetProjectFile());
    std::string reason;
    const auto descriptor = projectText ? core::ProjectFile::Read(*projectText, reason) : std::nullopt;
    if (!descriptor)
    {
        return fail("Project.rproject cannot be read " + reason);
    }
    const auto config = ReadSettings(project.GetConfigFile());
    const std::string scene = config ? DeployedConfig::GetStartupScene(*config) : std::string();
    if (scene.empty())
    {
        return fail("the project has no startup scene: set sys.Project.StartupScene in ProjectSettings/Engine.ini");
    }
    if (!write(std::string(core::ProjectFile::kFileName), core::ProjectFile::Write(*descriptor)) ||
        !write("ProjectSettings/Engine.ini", DeployedConfig::Make(*config)))
    {
        return false;
    }
    for (const fs::path& optional : {project.GetScalabilityFile(), project.GetLayersFile()})
    {
        if (fs::exists(optional, error) &&
            !copy(optional, "ProjectSettings/" + core::Paths::ToUtf8(optional.filename()).value_or("?")))
        {
            return false;
        }
    }

    const std::string cookedFolder = std::string(core::GameContentLocator::kCookedFolder) + "/";
    const fs::path manifestFile = cooked / core::ManifestFormat::kFileName;
    const core::AssetBuffer manifest = ReadTable(manifestFile);
    core::ManifestView view;
    if (manifest.IsEmpty() || core::ManifestView::Open(manifest.GetBytes(), view) != core::AssetReadResult::Success)
    {
        return fail("the cooked manifest cannot be read");
    }
    const core::ManifestEntry* const startup = view.Find(core::AssetId::FromPath(scene));
    if (startup == nullptr || startup->m_type != core::AssetType::Scene || view.GetPath(*startup) != scene)
    {
        return fail("the startup scene \"" + scene + "\" is not a scene of the cooked project");
    }
    for (const core::ManifestEntry& entry : view.GetEntries())
    {
        const std::string path(view.GetPath(entry));
        for (const core::AssetId dependency : view.GetDependencies(entry))
        {
            if (view.Find(dependency) == nullptr)
            {
                return fail("\"" + path + "\" needs an asset that is not in the manifest");
            }
        }
        const auto relative = core::Paths::FromUtf8(path);
        if (!relative || !core::AssetPath::IsValid(path) || fs::file_size(cooked / *relative, error) != entry.m_fileSize ||
            error)
        {
            return fail("the cooked file \"" + path + "\" is missing or has another size");
        }
        if (!copy(cooked / *relative, cookedFolder + path))
        {
            return false;
        }
    }
    if (!copy(manifestFile, cookedFolder + std::string(core::ManifestFormat::kFileName)))
    {
        return false;
    }
    const std::string pipelineName(core::PipelineSetFormat::kFileName);
    const fs::path pipelineFile = cooked / core::PipelineSetFormat::kFileName;
    if (!fs::exists(pipelineFile, error))
    {
        report.AddWarning("there is no " + pipelineName + ": the game compiles its pipelines when it first draws them");
        return true;
    }
    const core::AssetBuffer pipelines = ReadTable(pipelineFile);
    core::PipelineSetView set;
    if (pipelines.IsEmpty() ||
        core::PipelineSetView::Open(pipelines.GetBytes(), set) != core::AssetReadResult::Success)
    {
        return fail("the cooked " + pipelineName + " cannot be read");
    }
    return copy(pipelineFile, cookedFolder + pipelineName);
}

} // namespace reality::cooker
