// Offline asset cooker. It only translates the command line: the work is in Cook/Cooker.
#include <Cook/CookCommandLine.h>
#include <Cook/CookSettingsCVars.h>
#include <Cook/GraphPreviewCommand.h>
#include <Cook/Cooker.h>
#include <Cook/MetadataCreator.h>
#include <Import/ModelAssetImporter.h>
#include <Material/ShaderToolDefaults.h>
#include <Project/ExportCommandLine.h>
#include <Project/ProjectExporter.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/CVarCommandLine.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityCore/Platform/PlatformPaths.h>

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace
{

constexpr int kExitSuccess = 0;
constexpr int kExitCookFailed = 1;
constexpr int kExitBadArguments = 2;

// Each line whole and at once, also through a pipe: the editor follows them.
void PrintLine(std::FILE* stream, std::string_view prefix, std::string_view text)
{
    const std::string line = std::string(prefix) + std::string(text) + "\n";
    std::fputs(line.c_str(), stream);
    std::fflush(stream);
}

int RunExport(const std::vector<std::string>& arguments)
{
    using namespace reality;
    std::string error;
    auto request = cooker::ExportCommandLine::Parse(arguments, error);
    if (!request)
    {
        std::fprintf(stderr, "error: %s\n%s\n", error.c_str(), cooker::ExportCommandLine::Usage());
        return kExitBadArguments;
    }
    if (!core::CVarCommandLine::Load(arguments, core::CVarRegistry::Get()).empty())
    {
        PrintLine(stderr, "error: ", "malformed --cvar option");
        return kExitBadArguments;
    }
    if (const auto executable = core::PlatformPaths::ExecutablePath())
    {
        request->m_toolsDirectory = executable->parent_path();
    }
    cooker::CookReport report;
    const auto result = cooker::ProjectExporter::Run(*request, cooker::CookSettingsCVars::Read(), report,
                                                     [](std::string_view stage) { PrintLine(stdout, "export: ", stage); });
    for (const std::string& warning : report.GetWarnings())
    {
        PrintLine(stderr, "warning: ", warning);
    }
    for (const std::string& message : report.GetErrors())
    {
        PrintLine(stderr, "error: ", message);
    }
    if (!result)
    {
        return kExitCookFailed;
    }
    PrintLine(stdout, "exported: ", core::Paths::ToUtf8(result->m_executable).value_or("?"));
    return kExitSuccess;
}

// --compile-graph reads no project: only the options of the tools and the CVars.
int RunGraphPreview(const std::vector<std::string>& arguments)
{
    using namespace reality;
    if (!core::CVarCommandLine::Load(arguments, core::CVarRegistry::Get()).empty())
    {
        PrintLine(stderr, "AssetCooker: ", "malformed --cvar option");
        return kExitBadArguments;
    }
    const auto option = [&arguments](std::string_view name) {
        for (std::size_t i = 0; i + 1 < arguments.size(); ++i)
        {
            if (arguments[i] == name)
            {
                return core::Paths::FromUtf8(arguments[i + 1]).value_or(std::filesystem::path());
            }
        }
        return std::filesystem::path();
    };
    const cooker::CookSettings settings = cooker::CookSettingsCVars::Read();
    return cooker::GraphPreviewCommand::Run(
        arguments,
        cooker::ShaderToolDefaults::MakeTools(option("--dxc"), option("--spirv-val"), settings.shaderTimeout),
        cooker::ShaderToolDefaults::GetShaderDirectory(option("--shader-include")));
}

} // namespace

int main()
{
    using namespace reality;

    const auto arguments = core::PlatformCommandLine::GetArguments();
    if (!arguments)
    {
        std::fputs("AssetCooker: cannot read the command line\n", stderr);
        return kExitBadArguments;
    }
    if (cooker::ExportCommandLine::IsExport(*arguments))
    {
        return RunExport(*arguments);
    }
    if (cooker::GraphPreviewCommand::IsRequested(*arguments))
    {
        return RunGraphPreview(*arguments);
    }
    std::string error;
    auto request = cooker::CookCommandLine::Parse(*arguments, error);
    if (!request)
    {
        std::fprintf(stderr, "AssetCooker: %s\n%s\n", error.c_str(), cooker::CookCommandLine::Usage());
        return kExitBadArguments;
    }
    if (request->showHelp)
    {
        std::puts(cooker::CookCommandLine::Usage());
        return kExitSuccess;
    }
    if (!core::CVarCommandLine::Load(*arguments, core::CVarRegistry::Get()).empty())
    {
        std::fputs("AssetCooker: malformed --cvar option\n", stderr);
        return kExitBadArguments;
    }

    // The cooker next to an editor or a player checks against their shaders.
    if (const auto executable = core::PlatformPaths::ExecutablePath(); executable && request->shaderDirectory.empty())
    {
        std::error_code status;
        if (std::filesystem::is_directory(executable->parent_path() / "Shaders", status))
        {
            request->shaderDirectory = executable->parent_path() / "Shaders";
        }
    }
    // A project gets the content of the engine that is next to the cooker.
    if (const auto executable = core::PlatformPaths::ExecutablePath();
        executable && request->isProject && request->engineContentDirectory.empty())
    {
        std::error_code status;
        if (std::filesystem::is_directory(executable->parent_path() / "Content", status))
        {
            request->engineContentDirectory = executable->parent_path() / "Content";
        }
    }

    cooker::CookReport report;
    const cooker::CookSettings settings = cooker::CookSettingsCVars::Read();
    bool succeeded = true;
    if (request->createMetadata)
    {
        const auto written = cooker::MetadataCreator::Create(request->sourceDirectory, settings, report);
        if (written)
        {
            for (const std::string& file : *written)
            {
                std::printf("wrote %s\n", file.c_str());
            }
        }
        succeeded = written.has_value();
    }
    else if (request->imports.empty())
    {
        succeeded = cooker::Cooker::Run(*request, settings, report);
        if (succeeded && !request->cacheDirectory.empty())
        {
            std::printf("cache: %zu reused, %zu cooked\n", report.GetReusedCount(), report.GetCookedCount());
        }
    }
    // Each model on its own: one that fails does not stop the others.
    for (const std::string& model : request->imports)
    {
        cooker::CookReport importReport;
        const auto imported =
            cooker::ModelAssetImporter::Import(request->sourceDirectory, model, settings, importReport);
        for (const std::string& warning : importReport.GetWarnings())
        {
            std::fprintf(stderr, "warning: %s\n", warning.c_str());
        }
        for (const std::string& message : importReport.GetErrors())
        {
            std::fprintf(stderr, "error: %s\n", message.c_str());
        }
        if (imported)
        {
            for (const std::string& file : imported->writtenFiles)
            {
                std::printf("wrote %s\n", file.c_str());
            }
        }
        succeeded = succeeded && imported.has_value();
    }
    for (const std::string& warning : report.GetWarnings())
    {
        std::fprintf(stderr, "warning: %s\n", warning.c_str());
    }
    for (const std::string& message : report.GetErrors())
    {
        std::fprintf(stderr, "error: %s\n", message.c_str());
    }
    return succeeded ? kExitSuccess : kExitCookFailed;
}
