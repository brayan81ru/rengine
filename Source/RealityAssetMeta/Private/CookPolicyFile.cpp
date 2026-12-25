#include <RealityAssetMeta/CookPolicyFile.h>

#include <CookLayersJson.h>
#include <JsonText.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>

#include <algorithm>

namespace reality::assetmeta
{

namespace
{

bool IsSameIgnoringCase(std::string_view a, std::string_view b) noexcept
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [&lower](char x, char y) { return lower(x) == lower(y); });
}

bool ReadProfiles(const rapidjson::Value& list, CookPolicy& policy, std::vector<std::string>& errors)
{
    if (!list.IsArray())
    {
        errors.emplace_back("profiles: expected a list");
        return false;
    }
    bool isValid = true;
    for (const rapidjson::Value& value : list.GetArray())
    {
        const std::string where = "profiles[" + std::to_string(policy.m_profiles.size()) + "]: ";
        if (!value.IsObject() || !JsonText::CheckMembers(value, {"name", "platform"}, where, errors))
        {
            errors.push_back(where + "expected an object with \"name\" and \"platform\"");
            return false;
        }
        const rapidjson::Value* const name = JsonText::Find(value, "name");
        const rapidjson::Value* const platform = JsonText::Find(value, "platform");
        const auto found = platform != nullptr && platform->IsString()
                               ? CookPlatforms::FindByName(JsonText::View(*platform))
                               : std::nullopt;
        if (name == nullptr || !name->IsString() || !CookPolicyFile::IsValidProfileName(JsonText::View(*name)) || !found)
        {
            errors.push_back(where + "it needs a \"name\" of up to 64 characters of [A-Za-z0-9 _-] and a "
                                     "\"platform\": windows, linux or macos");
            isValid = false;
            continue;
        }
        const std::string_view text = JsonText::View(*name);
        if (std::any_of(policy.m_profiles.begin(), policy.m_profiles.end(),
                        [text](const CookProfile& other) { return IsSameIgnoringCase(other.m_name, text); }))
        {
            errors.push_back(where + "the name \"" + std::string(text) + "\" is repeated");
            isValid = false;
            continue;
        }
        policy.m_profiles.push_back({std::string(text), *found});
    }
    return isValid;
}

bool ReadImporters(const core::TypeRegistry& types, const rapidjson::Value& object, CookPolicy& policy,
                   std::vector<std::string>& errors)
{
    if (!object.IsObject())
    {
        errors.emplace_back("importers: expected an object");
        return false;
    }
    bool isValid = true;
    for (const auto& member : object.GetObject())
    {
        const std::string_view name = JsonText::View(member.name);
        const std::string where = "importers." + std::string(name) + ".";
        const auto kind = AssetImporterKinds::FindByName(name);
        if (!kind || std::holds_alternative<std::monostate>(AssetMetaTypes::MakeCookSettings(*kind)) ||
            policy.m_layers.contains(*kind) || !member.value.IsObject())
        {
            errors.push_back("importers: \"" + std::string(name) +
                             "\" is repeated, not an object, or not an importer with cooking settings");
            isValid = false;
            continue;
        }
        const rapidjson::Value* const version = JsonText::Find(member.value, "importerVersion");
        if (!JsonText::CheckMembers(member.value, {"importerVersion", "cook", "platforms", "profiles"}, where,
                                    errors) ||
            version == nullptr || !version->IsUint() || version->GetUint() == 0 ||
            version->GetUint() > AssetImporterKinds::GetSettingsVersion(*kind))
        {
            errors.push_back(where + "importerVersion: missing, or of a newer version of the engine");
            isValid = false;
            continue;
        }
        CookLayers layers{CookSettingsPatch(*kind), {}, {}};
        if (!CookLayersJson::Read(types, *kind, member.value, where, layers, errors))
        {
            isValid = false;
            continue;
        }
        policy.m_layers.emplace(*kind, std::move(layers));
    }
    return isValid;
}

} // namespace

bool CookPolicyFile::IsValidProfileName(std::string_view name) noexcept
{
    return !name.empty() && name.size() <= 64 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' ||
               c == '-';
    });
}

std::optional<CookPolicy> CookPolicyFile::Read(const core::TypeRegistry& types, std::string_view text,
                                               std::vector<std::string>& errors)
{
    rapidjson::Document document;
    if (!JsonText::Parse(text, document, errors) ||
        !JsonText::CheckMembers(document, {"version", "profiles", "importers"}, {}, errors))
    {
        return std::nullopt;
    }
    const rapidjson::Value* const version = JsonText::Find(document, "version");
    if (version == nullptr || !version->IsUint() || version->GetUint() != kVersion)
    {
        errors.emplace_back("version: missing or not supported");
        return std::nullopt;
    }
    CookPolicy policy;
    bool isValid = true;
    if (const rapidjson::Value* const profiles = JsonText::Find(document, "profiles"))
    {
        isValid = ReadProfiles(*profiles, policy, errors);
    }
    if (const rapidjson::Value* const importers = JsonText::Find(document, "importers"))
    {
        isValid = ReadImporters(types, *importers, policy, errors) && isValid;
    }
    if (!isValid)
    {
        return std::nullopt;
    }
    return policy;
}

std::string CookPolicyFile::Write(const core::TypeRegistry& types, const CookPolicy& policy)
{
    rapidjson::StringBuffer buffer;
    JsonText::Writer writer(buffer);
    JsonText::Configure(writer);
    writer.StartObject();
    writer.Key("version");
    writer.Uint(kVersion);
    if (!policy.m_profiles.empty())
    {
        writer.Key("profiles");
        writer.StartArray();
        for (const CookProfile& profile : policy.m_profiles)
        {
            writer.StartObject();
            writer.Key("name");
            JsonText::String(writer, profile.m_name);
            writer.Key("platform");
            JsonText::String(writer, CookPlatforms::GetName(profile.m_platform));
            writer.EndObject();
        }
        writer.EndArray();
    }
    if (!policy.m_layers.empty())
    {
        writer.Key("importers");
        writer.StartObject();
        for (const auto& [kind, layers] : policy.m_layers)
        {
            JsonText::Key(writer, AssetImporterKinds::GetName(kind));
            writer.StartObject();
            writer.Key("importerVersion");
            writer.Uint(AssetImporterKinds::GetSettingsVersion(kind));
            CookLayersJson::Write(writer, types, layers);
            writer.EndObject();
        }
        writer.EndObject();
    }
    writer.EndObject();
    return JsonText::Take(buffer);
}

} // namespace reality::assetmeta
