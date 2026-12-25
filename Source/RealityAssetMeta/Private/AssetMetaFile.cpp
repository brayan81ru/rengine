#include <RealityAssetMeta/AssetMetaFile.h>

#include <CookLayersJson.h>
#include <JsonText.h>
#include <SettingsJson.h>

#include <RealityAssetMeta/AssetIdentity.h>
#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/SettingsValidator.h>

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>

namespace reality::assetmeta
{

std::optional<AssetMeta> AssetMetaFile::MakeDefault(std::string_view sourcePath)
{
    const auto kind = AssetImporterKinds::FromSourcePath(sourcePath);
    if (!kind)
    {
        return std::nullopt;
    }
    return AssetMeta{*kind, AssetIdentity::FromSourcePath(sourcePath), AssetMetaTypes::MakeImportSettings(*kind),
                     CookLayers{CookSettingsPatch(*kind), {}, {}}};
}

std::optional<AssetMeta> AssetMetaFile::Read(const core::TypeRegistry& types, std::string_view sourcePath,
                                             std::string_view text, std::vector<std::string>& errors)
{
    rapidjson::Document document;
    if (!JsonText::Parse(text, document, errors) ||
        !JsonText::CheckMembers(
            document, {"version", "identity", "importer", "importerVersion", "import", "cook", "platforms", "profiles"},
            {}, errors))
    {
        return std::nullopt;
    }
    const rapidjson::Value* const version = JsonText::Find(document, "version");
    const rapidjson::Value* const identity = JsonText::Find(document, "identity");
    const rapidjson::Value* const importer = JsonText::Find(document, "importer");
    const rapidjson::Value* const importerVersion = JsonText::Find(document, "importerVersion");
    if (version == nullptr || !version->IsUint() || version->GetUint() != kVersion)
    {
        errors.emplace_back("version: missing or not supported");
        return std::nullopt;
    }
    if (identity == nullptr || !identity->IsString() || !AssetIdentity::IsValid(JsonText::View(*identity)))
    {
        errors.emplace_back("identity: it must be a logical path without extension, such as \"Props/Crate\"");
        return std::nullopt;
    }
    const auto kind = importer != nullptr && importer->IsString()
                          ? AssetImporterKinds::FindByName(JsonText::View(*importer))
                          : std::nullopt;
    if (!kind)
    {
        errors.emplace_back("importer: missing or unknown");
        return std::nullopt;
    }
    if (AssetImporterKinds::FromSourcePath(sourcePath) != kind)
    {
        errors.push_back("importer: " + std::string(AssetImporterKinds::GetName(*kind)) +
                         " is not the one of the extension of the source");
        return std::nullopt;
    }
    if (importerVersion == nullptr || !importerVersion->IsUint() || importerVersion->GetUint() == 0 ||
        importerVersion->GetUint() > AssetImporterKinds::GetSettingsVersion(*kind))
    {
        errors.emplace_back("importerVersion: missing, or of a newer version of the engine");
        return std::nullopt;
    }

    AssetMeta meta{*kind, std::string(JsonText::View(*identity)), AssetMetaTypes::MakeImportSettings(*kind),
                   CookLayers{CookSettingsPatch(*kind), {}, {}}};
    bool isValid = true;
    if (const rapidjson::Value* const import = JsonText::Find(document, "import"))
    {
        const core::TypeInfo* const type = AssetMetaTypes::GetType(types, meta.m_import);
        if (!import->IsObject() || (type == nullptr && import->MemberCount() != 0))
        {
            errors.emplace_back("import: expected an object, empty for an importer without import settings");
            isValid = false;
        }
        else if (type != nullptr)
        {
            isValid = SettingsJson::Read(*type, *import, AssetMetaTypes::GetData(meta.m_import), "import", errors);
            if (isValid)
            {
                for (const std::string& problem : SettingsValidator::Validate(meta.m_import))
                {
                    errors.push_back("import." + problem);
                    isValid = false;
                }
            }
        }
    }
    isValid = CookLayersJson::Read(types, *kind, document, {}, meta.m_cook, errors) && isValid;
    if (!isValid)
    {
        return std::nullopt;
    }
    return meta;
}

std::string AssetMetaFile::Write(const core::TypeRegistry& types, const AssetMeta& meta)
{
    rapidjson::StringBuffer buffer;
    JsonText::Writer writer(buffer);
    JsonText::Configure(writer);
    writer.StartObject();
    writer.Key("version");
    writer.Uint(kVersion);
    writer.Key("identity");
    JsonText::String(writer, meta.m_identity);
    writer.Key("importer");
    JsonText::String(writer, AssetImporterKinds::GetName(meta.m_importer));
    writer.Key("importerVersion");
    writer.Uint(AssetImporterKinds::GetSettingsVersion(meta.m_importer));
    if (const core::TypeInfo* const type = AssetMetaTypes::GetType(types, meta.m_import))
    {
        AssetImportSettings settings = meta.m_import;
        AssetImportSettings defaults = AssetMetaTypes::MakeImportSettings(meta.m_importer);
        if (settings != defaults)
        {
            writer.Key("import");
            SettingsJson::Write(writer, *type, AssetMetaTypes::GetData(settings), AssetMetaTypes::GetData(defaults));
        }
    }
    CookLayersJson::Write(writer, types, meta.m_cook);
    writer.EndObject();
    return JsonText::Take(buffer);
}

} // namespace reality::assetmeta
