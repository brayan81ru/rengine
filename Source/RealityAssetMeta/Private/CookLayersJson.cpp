#include <CookLayersJson.h>

#include <SettingsJson.h>

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityAssetMeta/SettingsValidator.h>

#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <algorithm>

namespace reality::assetmeta
{

namespace
{

// Reads the members of an object of settings into the patch. prefix: "" or "Clusters.".
bool ReadMembers(const core::TypeRegistry& types, const core::TypeInfo& type, const rapidjson::Value& object,
                 const std::string& prefix, const std::string& where, AssetCookSettings& values,
                 CookSettingsPatch& patch, std::vector<std::string>& errors)
{
    bool isValid = true;
    std::vector<std::string_view> found;
    for (const auto& member : object.GetObject())
    {
        const std::string_view name = JsonText::View(member.name);
        const std::string path = prefix + std::string(name);
        if (std::find(found.begin(), found.end(), name) != found.end())
        {
            errors.push_back(where + path + ": repeated key");
            isValid = false;
            continue;
        }
        found.push_back(name);
        const auto property =
            std::find_if(type.m_properties.begin(), type.m_properties.end(),
                         [name](const core::PropertyInfo& candidate) { return candidate.m_name == name; });
        if (property == type.m_properties.end())
        {
            errors.push_back(where + path + ": unknown setting");
            isValid = false;
            continue;
        }
        if (property->m_type->m_kind == core::TypeKind::Struct)
        {
            if (!member.value.IsObject())
            {
                errors.push_back(where + path + ": expected an object");
                isValid = false;
                continue;
            }
            isValid = ReadMembers(types, *property->m_type, member.value, path + ".", where, values, patch, errors) &&
                      isValid;
            continue;
        }
        const core::TypeInfo& root = *AssetMetaTypes::GetType(types, values);
        const core::PropertyTarget target = core::PropertyPath::Find(root, AssetMetaTypes::GetData(values), path);
        if (!SettingsJson::Read(*target.m_type, member.value, target.m_value, where + path, errors))
        {
            isValid = false;
            continue;
        }
        patch.Set(types, path, values);
    }
    return isValid;
}

bool ReadPatch(const core::TypeRegistry& types, AssetImporterKind kind, const rapidjson::Value& object,
               const std::string& where, CookSettingsPatch& patch, std::vector<std::string>& errors)
{
    if (!object.IsObject())
    {
        errors.push_back(where + "expected an object");
        return false;
    }
    AssetCookSettings values = AssetMetaTypes::MakeCookSettings(kind);
    const core::TypeInfo* const type = AssetMetaTypes::GetType(types, values);
    if (type == nullptr)
    {
        if (object.MemberCount() == 0)
        {
            return true;
        }
        errors.push_back(where + "this importer has no cooking settings");
        return false;
    }
    if (!ReadMembers(types, *type, object, {}, where, values, patch, errors))
    {
        return false;
    }
    const std::vector<std::string> problems = SettingsValidator::Validate(values);
    for (const std::string& problem : problems)
    {
        errors.push_back(where + problem);
    }
    return problems.empty();
}

void WriteMembers(JsonText::Writer& writer, const core::TypeInfo& type, const void* object,
                  const CookSettingsPatch& patch, const std::string& prefix)
{
    writer.StartObject();
    for (const core::PropertyInfo& property : type.m_properties)
    {
        const std::string path = prefix + property.m_name;
        if (property.m_type->m_kind == core::TypeKind::Struct)
        {
            const std::string inside = path + ".";
            const auto paths = patch.GetPaths();
            if (std::any_of(paths.begin(), paths.end(),
                            [&inside](const std::string& other) { return other.starts_with(inside); }))
            {
                JsonText::Key(writer, property.m_name);
                WriteMembers(writer, *property.m_type, property.GetPointer(object), patch, inside);
            }
        }
        else if (patch.Has(path))
        {
            JsonText::Key(writer, property.m_name);
            SettingsJson::Write(writer, *property.m_type, property.GetPointer(object), nullptr);
        }
    }
    writer.EndObject();
}

void WritePatch(JsonText::Writer& writer, const core::TypeRegistry& types, const CookSettingsPatch& patch)
{
    AssetCookSettings values = patch.GetValues();
    WriteMembers(writer, *AssetMetaTypes::GetType(types, values), AssetMetaTypes::GetData(values), patch, {});
}

} // namespace

bool CookLayersJson::Read(const core::TypeRegistry& types, AssetImporterKind kind, const rapidjson::Value& object,
                          const std::string& where, CookLayers& layers, std::vector<std::string>& errors)
{
    layers.m_base = CookSettingsPatch(kind);
    bool isValid = true;
    if (const rapidjson::Value* const cook = JsonText::Find(object, "cook"))
    {
        isValid = ReadPatch(types, kind, *cook, where + "cook.", layers.m_base, errors);
    }
    for (const char* key : {"platforms", "profiles"})
    {
        const rapidjson::Value* const group = JsonText::Find(object, key);
        if (group == nullptr)
        {
            continue;
        }
        if (!group->IsObject())
        {
            errors.push_back(where + key + ": expected an object");
            isValid = false;
            continue;
        }
        std::vector<std::string_view> found;
        for (const auto& member : group->GetObject())
        {
            const std::string_view name = JsonText::View(member.name);
            const std::string prefix = where + key + "." + std::string(name) + ".";
            const auto platform = CookPlatforms::FindByName(name);
            const bool isPlatform = std::string_view(key) == "platforms";
            if (name.empty() || std::find(found.begin(), found.end(), name) != found.end() || (isPlatform && !platform))
            {
                errors.push_back(where + key + ": repeated or unknown key \"" + std::string(name) + "\"");
                isValid = false;
                continue;
            }
            found.push_back(name);
            CookSettingsPatch patch(kind);
            if (!ReadPatch(types, kind, member.value, prefix, patch, errors))
            {
                isValid = false;
                continue;
            }
            if (patch.IsEmpty())
            {
                continue;
            }
            if (isPlatform)
            {
                layers.m_platforms.emplace(*platform, std::move(patch));
            }
            else
            {
                layers.m_profiles.emplace(std::string(name), std::move(patch));
            }
        }
    }
    return isValid;
}

void CookLayersJson::Write(JsonText::Writer& writer, const core::TypeRegistry& types, const CookLayers& layers)
{
    if (!layers.m_base.IsEmpty())
    {
        writer.Key("cook");
        WritePatch(writer, types, layers.m_base);
    }
    if (!layers.m_platforms.empty())
    {
        writer.Key("platforms");
        writer.StartObject();
        for (const auto& [platform, patch] : layers.m_platforms)
        {
            JsonText::Key(writer, CookPlatforms::GetName(platform));
            WritePatch(writer, types, patch);
        }
        writer.EndObject();
    }
    if (!layers.m_profiles.empty())
    {
        writer.Key("profiles");
        writer.StartObject();
        for (const auto& [profile, patch] : layers.m_profiles)
        {
            JsonText::Key(writer, profile);
            WritePatch(writer, types, patch);
        }
        writer.EndObject();
    }
}

} // namespace reality::assetmeta
