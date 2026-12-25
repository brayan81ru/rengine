#include <Project/ProjectExporter.h>

#include <Cook/CookReport.h>
#include <Cook/CookRequest.h>
#include <Cook/CookSettings.h>
#include <Cook/Cooker.h>
#include <Project/DeployedConfig.h>
#include <Project/ExportAudit.h>
#include <Project/ExportOutput.h>
#include <Project/GameFolderWriter.h>
#include <Project/PlayerPackageCopier.h>
#include <Project/PlayerPackageFile.h>
#include <Project/PlayerPackageLocator.h>
#include <Project/ProjectCookRequest.h>

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityAssetMeta/CookPolicyFile.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformFileLock.h>
#include <RealityCore/Project/GameContentLocator.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <system_error>
#include <vector>

namespace reality::cooker
{

namespace
{

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxSettingsBytes = 4 * 1024 * 1024;

std::optional<std::string> ReadSettings(const fs::path& file)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    return !error && size <= kMaxSettingsBytes ? core::FileSystem::ReadText(file) : std::nullopt;
}

// The platform of the profile of Assets.rcook.
std::optional<assetmeta::CookPlatform> FindPlatform(const core::ProjectLayout& project, const std::string& profile,
                                                    CookReport& report)
{
    const auto text = ReadSettings(project.GetCookPolicyFile());
    if (!text)
    {
        report.AddError("the project has no deployment profiles (ProjectSettings/Assets.rcook)");
        return std::nullopt;
    }
    core::TypeRegistry types;
    assetmeta::AssetMetaTypes::Register(types);
    types.Freeze();
    std::vector<std::string> errors;
    const auto policy = assetmeta::CookPolicyFile::Read(types, *text, errors);
    for (const std::string& message : errors)
    {
        report.AddError("Assets.rcook: " + message);
    }
    const auto target = policy ? policy->MakeTarget(profile) : std::nullopt;
    if (!target || !target->m_platform)
    {
        report.AddError("there is no deployment profile \"" + profile + "\" in Assets.rcook");
        return std::nullopt;
    }
    return target->m_platform;
}

// A package older than the cooker may not have the shaders nor the formats of this engine.
void WarnIfOlder(const PlayerPackage& package, const fs::path& tools, CookReport& report)
{
    std::error_code error;
    const auto packed = fs::last_write_time(package.m_directory / PlayerPackageFile::kFileName, error);
    if (error)
    {
        return;
    }
    for (const char* const name : {"AssetCooker.exe", "AssetCooker"})
    {
        const auto built = fs::last_write_time(tools / name, error);
        if (!error && built > packed)
        {
            report.AddWarning("the Player package is older than AssetCooker: build the target PlayerPackage again if "
                              "the engine has changed");
            return;
        }
    }
}

} // namespace

std::optional<ExportResult> ProjectExporter::Run(const ExportRequest& request, const CookSettings& settings,
                                                 CookReport& report,
                                                 const std::function<void(std::string_view)>& onStage)
{
    const auto stage = [&onStage](const std::string& text) {
        if (onStage)
        {
            onStage(text);
        }
    };
    const auto fail = [&report](const std::string& message) -> std::optional<ExportResult> {
        report.SetContext({});
        report.AddError(message);
        return std::nullopt;
    };
    const core::ProjectLayout& project = request.m_project;

    // What is fast, before cooking.
    stage("Checking the project");
    const auto projectText = ReadSettings(project.GetProjectFile());
    std::string reason;
    const auto descriptor = projectText ? core::ProjectFile::Read(*projectText, reason) : std::nullopt;
    if (!descriptor)
    {
        return fail("Project.rproject cannot be read " + reason);
    }
    const auto platform = FindPlatform(project, request.m_profile, report);
    if (!platform)
    {
        return std::nullopt;
    }
    const auto config = ReadSettings(project.GetConfigFile());
    if (!config || DeployedConfig::GetStartupScene(*config).empty())
    {
        return fail("the project has no startup scene: set sys.Project.StartupScene in ProjectSettings/Engine.ini");
    }
    const auto package = PlayerPackageLocator::Find(*platform, request.m_playerDirectory, request.m_toolsDirectory,
                                                    REALITY_ENGINE_VERSION, reason);
    if (!package)
    {
        return fail(reason);
    }
    WarnIfOlder(*package, request.m_toolsDirectory, report);

    std::error_code error;
    if (!core::FileSystem::CreateDirectories(project.GetLibraryDirectory()))
    {
        return fail("cannot create the Library folder of the project");
    }
    const auto lock = core::PlatformFileLock::TryAcquire(project.GetLibraryDirectory() / "Export.lock");
    if (!lock)
    {
        return fail("another export of this project is running");
    }
    const auto profileFolder = core::Paths::FromUtf8(request.m_profile);
    const fs::path requested = !request.m_outputDirectory.empty() ? request.m_outputDirectory
                                                                  : project.GetBuildDirectory() / *profileFolder;
    const std::unique_ptr<ExportOutput> output = ExportOutput::Open(requested, project, reason);
    if (!output)
    {
        return fail(reason);
    }

    stage("Cooking assets for " + request.m_profile);
    CookRequest cook;
    cook.profile = request.m_profile;
    reason = ProjectCookRequest::Apply(project, cook);
    if (!reason.empty())
    {
        return fail(reason);
    }
    const auto data = core::Paths::FromUtf8(package->m_dataDirectory);
    cook.shaderDirectory = package->m_directory / PlayerPackageFile::kFilesFolder / *data / "Shaders";
    cook.requirePrograms = true;
    std::error_code noContent;
    if (std::filesystem::is_directory(request.m_toolsDirectory / "Content", noContent))
    {
        cook.engineContentDirectory = request.m_toolsDirectory / "Content";
        cook.engineContentOnDemand = true;
    }
    if (!Cooker::Run(cook, settings, report))
    {
        return std::nullopt;
    }

    stage("Copying the Player");
    const auto gameName = core::Paths::FromUtf8(descriptor->m_name + package->m_folderSuffix);
    if (!gameName)
    {
        return fail("the name of the project is not UTF-8");
    }
    const std::string folderName = descriptor->m_name + package->m_folderSuffix;
    const fs::path gameFolder = output->GetWorkDirectory() / *gameName;
    if (!core::FileSystem::CreateDirectories(gameFolder))
    {
        return fail("cannot create the folder of the game");
    }
    std::vector<std::string> files;
    std::string executable;
    report.SetContext({});
    if (!PlayerPackageCopier::Copy(*package, descriptor->m_name, gameFolder, files, executable, report))
    {
        return std::nullopt;
    }

    stage("Writing the game");
    const std::string dataPrefix = package->m_dataDirectory.empty() ? std::string() : package->m_dataDirectory + "/";
    const std::string contentName = dataPrefix + std::string(core::GameContentLocator::kDeployedFolder);
    std::vector<std::string> content;
    if (!GameFolderWriter::Write(project, cook.outputDirectory, gameFolder / *core::Paths::FromUtf8(contentName),
                                 content, report))
    {
        return std::nullopt;
    }
    for (const std::string& file : content)
    {
        files.push_back(contentName + "/" + file);
    }

    stage("Checking the export");
    const std::vector<std::string> forbidden = ExportAudit::FindForbidden(gameFolder);
    for (const std::string& file : forbidden)
    {
        report.AddError("\"" + file + "\" must not be distributed");
    }
    if (!forbidden.empty())
    {
        return std::nullopt;
    }
    ExportResult result;
    result.m_fileCount = files.size();
    for (std::string& file : files)
    {
        const std::uintmax_t size = fs::file_size(gameFolder / *core::Paths::FromUtf8(file), error);
        result.m_byteCount += error ? 0 : static_cast<std::uint64_t>(size);
        file = folderName + "/" + file;
    }

    stage("Replacing the previous export");
    reason = output->Commit({false, descriptor->m_name, request.m_profile,
                             std::string(assetmeta::CookPlatforms::GetName(*platform)), REALITY_ENGINE_VERSION,
                             std::move(files)});
    if (!reason.empty())
    {
        return fail(reason);
    }
    result.m_gameDirectory = output->GetOutputDirectory() / *gameName;
    result.m_executable = result.m_gameDirectory / *core::Paths::FromUtf8(executable);
    result.m_executable.make_preferred();
    return result;
}

} // namespace reality::cooker
