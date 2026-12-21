#include <RealityCore/Config/CVarIniFile.h>

#include "CVar/CVarEntry.h"
#include "Config/IniLine.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <system_error>

namespace reality::core
{
namespace
{

constexpr std::string_view kSection = "CVars";

// A safety bound, not a setting: the content is untrusted and a real file is a few KiB.
constexpr std::uintmax_t kMaxFileSize = 1024 * 1024;

ConfigLoadResult Read(const std::filesystem::path& path, std::string& text)
{
    std::error_code error;
    if (std::filesystem::status(path, error).type() == std::filesystem::file_type::not_found)
    {
        return ConfigLoadResult::NotFound;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (!error && size <= kMaxFileSize)
    {
        if (std::optional<std::string> content = FileSystem::ReadText(path))
        {
            text = std::move(*content);
            return ConfigLoadResult::Loaded;
        }
    }
    REALITY_LOG(LogCore, Warning, "Cannot read config file '{}' (limit {} bytes)",
                Paths::ToUtf8(path).value_or("?"), kMaxFileSize);
    return ConfigLoadResult::Unreadable;
}

// Whether the file already spells the value in another way, such as "1" for "true".
bool IsSameValue(const CVarRegistry& registry, const CVarAssignment& assignment, const std::string& written)
{
    const ICVar* cvar = registry.Find(assignment.m_name);
    if (cvar == nullptr)
    {
        return written == assignment.m_value;
    }
    const std::optional<CVarValue> value = CVarText::Parse(cvar->GetType(), written);
    return value && CVarText::Format(*value) == assignment.m_value;
}

// Whether Load would give this entry to a registered CVar. Only such an entry, when its layer no
// longer has a value, was cleared by the program; anything else in the file belongs to the user.
bool IsApplicable(const CVarRegistry& registry, CVarLayer layer, const IniDocument::Entry& entry)
{
    const ICVar* cvar = registry.Find(entry.first);
    return cvar != nullptr && CVarEntry::IsLayerAllowed(cvar->GetFlags(), layer) &&
           CVarText::Parse(cvar->GetType(), entry.second).has_value();
}

} // namespace

ConfigLoadResult CVarIniFile::Load(const std::filesystem::path& path, CVarLayer layer, CVarRegistry& registry)
{
    std::string text;
    const ConfigLoadResult result = Read(path, text);
    if (result != ConfigLoadResult::Loaded)
    {
        return result;
    }

    const IniDocument document = IniDocument::Parse(text);
    if (const std::vector<std::size_t>& malformed = document.GetMalformedLines(); !malformed.empty())
    {
        REALITY_LOG(LogCore, Warning, "Config file '{}': ignored {} malformed lines, the first is line {}",
                    Paths::ToUtf8(path).value_or("?"), malformed.size(), malformed.front());
    }

    std::vector<CVarAssignment> assignments;
    for (IniDocument::Entry& entry : document.GetEntries(kSection))
    {
        assignments.push_back({std::move(entry.first), std::move(entry.second)});
    }
    registry.ReplaceLayer(layer, assignments);
    return result;
}

bool CVarIniFile::Save(const std::filesystem::path& path, CVarLayer layer, const CVarRegistry& registry)
{
    if (layer == CVarLayer::Default)
    {
        REALITY_ASSERT_MSG(layer != CVarLayer::Default, "The Default layer cannot be saved");
        return false;
    }

    std::string previous;
    const ConfigLoadResult result = Read(path, previous);
    if (result == ConfigLoadResult::Unreadable)
    {
        return false;
    }

    IniDocument document = IniDocument::Parse(previous);
    const std::vector<CVarAssignment> assignments = registry.GetLayer(layer); // Sorted by name.
    for (const IniDocument::Entry& entry : document.GetEntries(kSection))
    {
        if (!std::ranges::binary_search(assignments, entry.first, {}, &CVarAssignment::m_name) &&
            IsApplicable(registry, layer, entry))
        {
            document.Remove(kSection, entry.first);
        }
    }
    for (const CVarAssignment& assignment : assignments)
    {
        if (!IniLine::IsValidValue(assignment.m_value))
        {
            REALITY_LOG(LogCore, Warning, "Not saved {}: its value is not UTF-8 text", assignment.m_name);
            continue;
        }
        const std::optional<std::string> written = document.Find(kSection, assignment.m_name);
        if (!written || !IsSameValue(registry, assignment, *written))
        {
            document.Set(kSection, assignment.m_name, assignment.m_value);
        }
    }

    const std::string text = document.ToText();
    if (result == ConfigLoadResult::Loaded && text == previous)
    {
        return true;
    }
    // A failure to create it makes the write fail.
    if (path.has_parent_path())
    {
        FileSystem::CreateDirectories(path.parent_path());
    }
    // Never produce a file that Load would refuse.
    return text.size() <= kMaxFileSize && FileSystem::WriteText(path, text);
}

} // namespace reality::core
