#include <Import/ImportFile.h>

#include <Output/LogicalPath.h>

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <algorithm>

namespace reality::cooker
{

namespace
{

using Value = rapidjson::Value;

constexpr unsigned int kVersion = 1;

std::string_view Text(const Value& value)
{
    return {value.GetString(), value.GetStringLength()};
}

// True if the object has no member but these, and none twice.
bool HasOnly(const Value& object, std::initializer_list<std::string_view> names)
{
    std::vector<std::string_view> found;
    for (const auto& member : object.GetObject())
    {
        const std::string_view name = Text(member.name);
        if (std::find(names.begin(), names.end(), name) == names.end() ||
            std::find(found.begin(), found.end(), name) != found.end())
        {
            return false;
        }
        found.push_back(name);
    }
    return true;
}

bool ReadSlot(const Value& value, ImportSlot& slot)
{
    if (!value.IsObject() || !HasOnly(value, {"name", "occurrence", "material"}) || !value.HasMember("name") ||
        !value.HasMember("material"))
    {
        return false;
    }
    const Value& name = value["name"];
    if (name.IsString() && Text(name).find('\0') == std::string_view::npos)
    {
        slot.key.name = std::string(Text(name));
    }
    else if (!name.IsNull())
    {
        return false;
    }
    if (value.HasMember("occurrence"))
    {
        if (!value["occurrence"].IsUint())
        {
            return false;
        }
        slot.key.occurrence = value["occurrence"].GetUint();
    }
    const Value& material = value["material"];
    if (material.IsNull())
    {
        return true;
    }
    if (!material.IsString() || !LogicalPath::IsValid(Text(material)) || !Text(material).ends_with(".rmat"))
    {
        return false;
    }
    slot.material = Text(material);
    return true;
}

} // namespace

std::optional<ImportFile> ImportFile::Read(std::span<const std::byte> text, CookReport& report)
{
    std::string_view json(reinterpret_cast<const char*>(text.data()), text.size());
    if (json.starts_with("\xEF\xBB\xBF"))
    {
        json.remove_prefix(3);
    }
    rapidjson::Document document;
    // Iterative, so that deep nesting does not overflow the stack. A zero byte would end the text early.
    if (json.find('\0') == std::string_view::npos)
    {
        document.Parse<rapidjson::kParseIterativeFlag | rapidjson::kParseValidateEncodingFlag>(json.data(),
                                                                                              json.size());
    }
    if (json.find('\0') != std::string_view::npos || document.HasParseError() || !document.IsObject() ||
        !HasOnly(document, {"version", "slots"}) || !document.HasMember("version") || !document.HasMember("slots") ||
        !document["slots"].IsArray())
    {
        report.AddError("not a valid import file: it must be a JSON object with \"version\" and \"slots\"");
        return std::nullopt;
    }
    if (!document["version"].IsUint() || document["version"].GetUint() != kVersion)
    {
        report.AddError("unsupported version of the import file");
        return std::nullopt;
    }
    ImportFile file;
    for (const Value& value : document["slots"].GetArray())
    {
        ImportSlot slot;
        const std::string number = std::to_string(file.slots.size());
        if (!ReadSlot(value, slot))
        {
            report.AddError("the slot number " + number +
                            " is not valid: it needs \"name\" (a text or null) and \"material\" (the asset path of a "
                            ".rmat, or null)");
            return std::nullopt;
        }
        if (file.Find(slot.key) != nullptr)
        {
            report.AddError("the slot number " + number + " is repeated");
            return std::nullopt;
        }
        file.slots.push_back(std::move(slot));
    }
    return file;
}

std::string ImportFile::Write() const
{
    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    const auto text = [&writer](std::string_view value) {
        writer.String(value.data(), static_cast<rapidjson::SizeType>(value.size()));
    };
    writer.StartObject();
    writer.Key("version");
    writer.Uint(kVersion);
    writer.Key("slots");
    writer.StartArray();
    for (const ImportSlot& slot : slots)
    {
        writer.StartObject();
        writer.Key("name");
        if (slot.key.name)
        {
            text(*slot.key.name);
        }
        else
        {
            writer.Null();
        }
        if (slot.key.occurrence != 0)
        {
            writer.Key("occurrence");
            writer.Uint(slot.key.occurrence);
        }
        writer.Key("material");
        if (slot.material.empty())
        {
            writer.Null();
        }
        else
        {
            text(slot.material);
        }
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    return std::string(buffer.GetString(), buffer.GetSize()) + "\n";
}

const ImportSlot* ImportFile::Find(const ImportSlotKey& key) const noexcept
{
    const auto found =
        std::find_if(slots.begin(), slots.end(), [&key](const ImportSlot& slot) { return slot.key == key; });
    return found != slots.end() ? &*found : nullptr;
}

} // namespace reality::cooker
