#include <Cook/Cooker.h>

#include <Cook/ModelCooker.h>
#include <Cook/SourceScanner.h>
#include <Output/AssetPathRegistry.h>
#include <Output/ManifestWriter.h>

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <exception>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::cooker
{

namespace
{

bool WriteAsset(const std::filesystem::path& root, const std::string& path, const std::vector<std::byte>& bytes,
                CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(path);
    if (relative)
    {
        const std::filesystem::path target = root / *relative;
        if (core::FileSystem::CreateDirectories(target.parent_path()) && core::FileSystem::WriteBinary(target, bytes))
        {
            return true;
        }
    }
    report.AddError("cannot write \"" + path + "\" in the output directory");
    return false;
}

} // namespace

bool Cooker::Run(const CookRequest& request, const CookSettings& settings, CookReport& report)
{
    std::error_code error;
    const std::filesystem::path sourceRoot = std::filesystem::canonical(request.sourceDirectory, error);
    if (error || !std::filesystem::is_directory(sourceRoot, error))
    {
        report.AddError("the source directory does not exist");
        return false;
    }

    const std::vector<SourceFile> sources = SourceScanner::Scan(sourceRoot, report);
    if (sources.empty())
    {
        report.AddError("there is no .glb nor .obj under the source directory");
    }

    std::vector<CookedAsset> assets;
    AssetPathRegistry paths;
    for (const SourceFile& source : sources)
    {
        report.SetContext(source.relativePath);
        try
        {
            for (CookedAsset& asset : ModelCooker::Cook(sourceRoot, source, settings, report))
            {
                if (paths.Add(asset.path, report))
                {
                    assets.push_back(std::move(asset));
                }
            }
        }
        catch (const std::exception& exception)
        {
            report.AddError(std::string("unexpected failure: ") + exception.what());
        }
    }
    report.SetContext({});
    if (report.HasErrors())
    {
        return false;
    }

    const std::vector<std::byte> manifest = ManifestWriter::Write(assets);
    for (const CookedAsset& asset : assets)
    {
        if (!WriteAsset(request.outputDirectory, asset.path, asset.bytes, report))
        {
            return false;
        }
    }
    return WriteAsset(request.outputDirectory, std::string(core::ManifestFormat::kFileName), manifest, report);
}

} // namespace reality::cooker
