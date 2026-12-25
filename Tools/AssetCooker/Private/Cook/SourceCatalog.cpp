#include <Cook/SourceCatalog.h>

#include <Cook/CookSettingsBridge.h>
#include <Output/LogicalPath.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPolicyFile.h>
#include <RealityAssetMeta/CookSettingsResolver.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

using assetmeta::AssetImporterKind;

// Empty, with an error, if the file cannot be read or is larger than the limit.
std::optional<std::string> ReadText(const std::filesystem::path& root, const std::string& path,
                                    const CookSettings& settings, CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(path);
    std::error_code error;
    const std::uintmax_t size = relative ? std::filesystem::file_size(root / *relative, error) : 0;
    auto text = relative && !error && size <= settings.maxSourceBytes ? core::FileSystem::ReadText(root / *relative)
                                                                      : std::nullopt;
    if (!text)
    {
        report.AddError("cannot read the file, or it is larger than sys.Cooker.MaxSourceFileMB");
    }
    return text;
}

// The extension of the main asset of a source.
std::string_view OutputExtension(AssetImporterKind kind) noexcept
{
    switch (kind)
    {
    case AssetImporterKind::Model:
        return ".rmesh";
    case AssetImporterKind::Texture:
        return ".dds";
    case AssetImporterKind::Font:
        return ".rfont";
    case AssetImporterKind::Material:
        return ".rmat";
    case AssetImporterKind::Scene:
        return ".rscene";
    case AssetImporterKind::Prefab:
        return ".rprefab";
    }
    return {};
}

std::string RepeatedIdentity(AssetImporterKind kind, const std::string& first, const std::string& firstIdentity,
                             const std::string& second, const std::string& identity)
{
    const std::string output = identity + std::string(OutputExtension(kind));
    std::string message = kind == AssetImporterKind::Material ? "two materials would be written to \""
                                                              : "two assets would be written to \"";
    message += output + "\": \"" + first + "\" and \"" + second + "\" ";
    message += firstIdentity == identity ? "have the same identity \"" + identity + "\""
                                         : "have identities that differ only in case";
    return message + ". If one is a copy of the other with its .rmeta, give it another \"identity\"";
}

} // namespace

SourceCatalog::SourceCatalog()
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
}

void SourceCatalog::ReadPolicy(const std::filesystem::path& file, CookReport& report)
{
    const std::string name(assetmeta::CookPolicyFile::kFileName);
    std::error_code error;
    if (!std::filesystem::exists(file, error))
    {
        return;
    }
    report.SetContext(name);
    const auto text = ReadText(file.parent_path(), name, *m_settings, report);
    if (!text)
    {
        return;
    }
    std::vector<std::string> errors;
    auto policy = assetmeta::CookPolicyFile::Read(m_types, *text, errors);
    for (const std::string& message : errors)
    {
        report.AddError(message);
    }
    if (policy)
    {
        m_policy = std::move(*policy);
    }
}

void SourceCatalog::Load(const std::filesystem::path& root, const ScanResult& sources, const CookSettings& settings,
                         CookReport& report, const std::filesystem::path& policyFile)
{
    m_settings = &settings;
    ReadPolicy(policyFile.empty() ? root / std::string(assetmeta::CookPolicyFile::kFileName) : policyFile, report);

    std::vector<std::string> paths = sources.images;
    paths.insert(paths.end(), sources.fonts.begin(), sources.fonts.end());
    paths.insert(paths.end(), sources.scenes.begin(), sources.scenes.end());
    paths.insert(paths.end(), sources.materials.begin(), sources.materials.end());
    paths.insert(paths.end(), sources.graphs.begin(), sources.graphs.end());
    for (const SourceFile& model : sources.models)
    {
        paths.push_back(model.relativePath);
    }
    for (const std::string& path : paths)
    {
        if (auto meta = assetmeta::AssetMetaFile::MakeDefault(path))
        {
            m_sources.emplace(path, Source{std::move(*meta), false});
        }
    }

    const auto warnUnknownProfiles = [this, &report](const assetmeta::CookLayers& layers) {
        for (const auto& [profile, patch] : layers.m_profiles)
        {
            if (!m_policy.MakeTarget(profile))
            {
                report.AddWarning("there is no profile \"" + profile + "\" in Assets.rcook: its settings are kept");
            }
        }
    };
    report.SetContext(std::string(assetmeta::CookPolicyFile::kFileName));
    for (const auto& [kind, layers] : m_policy.m_layers)
    {
        warnUnknownProfiles(layers);
    }
    for (const std::string& path : sources.metadata)
    {
        report.SetContext(path);
        const std::string sourcePath = path.substr(0, path.size() - assetmeta::AssetMetaFile::kExtension.size());
        const auto source = m_sources.find(sourcePath);
        if (source == m_sources.end())
        {
            report.AddWarning("it has no source with that name: it is ignored");
            continue;
        }
        const auto text = ReadText(root, path, settings, report);
        if (!text)
        {
            continue;
        }
        std::vector<std::string> errors;
        auto meta = assetmeta::AssetMetaFile::Read(m_types, sourcePath, *text, errors);
        for (const std::string& message : errors)
        {
            report.AddError(message);
        }
        if (meta)
        {
            warnUnknownProfiles(meta->m_cook);
            source->second = {std::move(*meta), true};
        }
    }
    report.SetContext({});
    for (const auto& [path, source] : m_sources)
    {
        const AssetImporterKind kind = source.meta.m_importer;
        const std::string& identity = source.meta.m_identity;
        if (!m_index.Add(kind, path, identity))
        {
            const std::string first(m_index.GetSource(kind, identity));
            report.AddError(RepeatedIdentity(kind, first, m_sources.at(first).meta.m_identity, path, identity));
        }
    }
}

bool SourceCatalog::SelectTarget(std::optional<assetmeta::CookPlatform> platform, const std::string& profile,
                                 CookReport& report)
{
    m_target = {platform, {}};
    if (profile.empty())
    {
        return true;
    }
    auto target = m_policy.MakeTarget(profile);
    if (!target)
    {
        report.AddError("there is no deployment profile \"" + profile + "\" in Assets.rcook (names are case sensitive)");
        return false;
    }
    m_target = std::move(*target);
    return true;
}

const assetmeta::AssetMeta* SourceCatalog::Find(std::string_view sourcePath) const
{
    const auto found = m_sources.find(sourcePath);
    return found != m_sources.end() ? &found->second.meta : nullptr;
}

bool SourceCatalog::HasMetadataFile(std::string_view sourcePath) const
{
    const auto found = m_sources.find(sourcePath);
    return found != m_sources.end() && found->second.hasFile;
}

std::string SourceCatalog::GetIdentity(std::string_view sourcePath) const
{
    const assetmeta::AssetMeta* const meta = Find(sourcePath);
    return meta != nullptr ? meta->m_identity : std::string(sourcePath.substr(0, sourcePath.find_last_of('.')));
}

std::vector<std::string> SourceCatalog::GetSourcePaths() const
{
    std::vector<std::string> paths;
    for (const auto& [path, source] : m_sources)
    {
        paths.push_back(path);
    }
    return paths;
}

CookSettings SourceCatalog::Resolve(AssetImporterKind kind, const assetmeta::CookLayers* asset) const
{
    CookSettings result = *m_settings;
    const assetmeta::AssetCookSettings defaults = CookSettingsBridge::FromRun(kind, *m_settings);
    if (!std::holds_alternative<std::monostate>(defaults))
    {
        CookSettingsBridge::Apply(
            assetmeta::CookSettingsResolver::Resolve(m_types, kind, defaults, m_policy, asset, m_target), result);
    }
    return result;
}

CookSettings SourceCatalog::Resolve(std::string_view sourcePath) const
{
    const assetmeta::AssetMeta* const meta = Find(sourcePath);
    return meta != nullptr ? Resolve(meta->m_importer, &meta->m_cook) : *m_settings;
}

CookSettings SourceCatalog::ResolveProject(AssetImporterKind kind) const
{
    return Resolve(kind, nullptr);
}

std::vector<std::byte> SourceCatalog::SerializeSettings(AssetImporterKind kind, const CookSettings& resolved) const
{
    assetmeta::AssetCookSettings settings = CookSettingsBridge::FromRun(kind, resolved);
    const core::TypeInfo* const type = assetmeta::AssetMetaTypes::GetType(m_types, settings);
    if (type == nullptr)
    {
        return {};
    }
    return core::ArchiveSerializer(m_types).Write(*type, assetmeta::AssetMetaTypes::GetData(settings));
}

std::string SourceCatalog::ResolveAssetPath(std::string_view assetPath,
                                            const std::function<bool(std::string_view)>& exists,
                                            CookReport& report) const
{
    const auto current = m_index.TranslateCurrentPath(assetPath);
    if (current && *current != assetPath && exists(*current))
    {
        if (!exists(assetPath))
        {
            return *current;
        }
        report.AddWarning("\"" + std::string(assetPath) + "\" is the identity of one asset and the current place of " +
                          "another, \"" + *current + "\": the first one is used");
    }
    return std::string(assetPath);
}

} // namespace reality::cooker
