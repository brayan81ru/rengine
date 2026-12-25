#include <RealityAssetMeta/AssetIndexFile.h>

#include <JsonText.h>

#include <RealityAssetMeta/AssetImporterKinds.h>

#include <algorithm>

namespace reality::assetmeta
{

std::optional<std::vector<AssetIndexEntry>> AssetIndexFile::Read(std::string_view text,
                                                                 std::vector<std::string>& errors)
{
    rapidjson::Document document;
    if (!JsonText::Parse(text, document, errors) ||
        !JsonText::CheckMembers(document, {"version", "sources"}, {}, errors))
    {
        return std::nullopt;
    }
    const rapidjson::Value* const version = JsonText::Find(document, "version");
    const rapidjson::Value* const sources = JsonText::Find(document, "sources");
    if (version == nullptr || !version->IsUint() || version->GetUint() != kVersion || sources == nullptr ||
        !sources->IsArray())
    {
        errors.emplace_back("not an index of this version: cook again");
        return std::nullopt;
    }
    std::vector<AssetIndexEntry> entries;
    for (const rapidjson::Value& value : sources->GetArray())
    {
        const std::string where = "sources[" + std::to_string(entries.size()) + "]: ";
        if (!value.IsObject() || !JsonText::CheckMembers(value, {"source", "importer", "outputs"}, where, errors))
        {
            errors.push_back(where + "not a valid entry");
            return std::nullopt;
        }
        const rapidjson::Value* const source = JsonText::Find(value, "source");
        const rapidjson::Value* const importer = JsonText::Find(value, "importer");
        const rapidjson::Value* const outputs = JsonText::Find(value, "outputs");
        const auto kind = importer != nullptr && importer->IsString()
                              ? AssetImporterKinds::FindByName(JsonText::View(*importer))
                              : std::nullopt;
        if (source == nullptr || !source->IsString() || !kind || outputs == nullptr || !outputs->IsArray() ||
            !std::all_of(outputs->Begin(), outputs->End(),
                         [](const rapidjson::Value& output) { return output.IsString(); }))
        {
            errors.push_back(where + "not a valid entry");
            return std::nullopt;
        }
        AssetIndexEntry entry;
        entry.m_sourcePath = JsonText::View(*source);
        entry.m_importer = *kind;
        for (const rapidjson::Value& output : outputs->GetArray())
        {
            entry.m_outputs.emplace_back(JsonText::View(output));
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

std::string AssetIndexFile::Write(std::span<const AssetIndexEntry> entries)
{
    std::vector<const AssetIndexEntry*> sorted;
    for (const AssetIndexEntry& entry : entries)
    {
        sorted.push_back(&entry);
    }
    std::sort(sorted.begin(), sorted.end(), [](const AssetIndexEntry* a, const AssetIndexEntry* b) {
        return a->m_sourcePath < b->m_sourcePath;
    });
    rapidjson::StringBuffer buffer;
    JsonText::Writer writer(buffer);
    JsonText::Configure(writer);
    writer.StartObject();
    writer.Key("version");
    writer.Uint(kVersion);
    writer.Key("sources");
    writer.StartArray();
    for (const AssetIndexEntry* entry : sorted)
    {
        writer.StartObject();
        writer.Key("source");
        JsonText::String(writer, entry->m_sourcePath);
        writer.Key("importer");
        JsonText::String(writer, AssetImporterKinds::GetName(entry->m_importer));
        writer.Key("outputs");
        writer.StartArray();
        for (const std::string& output : entry->m_outputs)
        {
            JsonText::String(writer, output);
        }
        writer.EndArray();
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    return JsonText::Take(buffer);
}

} // namespace reality::assetmeta
