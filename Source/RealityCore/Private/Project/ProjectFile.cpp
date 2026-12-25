#include <RealityCore/Project/ProjectFile.h>

#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Platform/Utf8.h>

#include <algorithm>
#include <array>
#include <charconv>

namespace reality::core
{
namespace
{

constexpr std::string_view kSection = "Project";
constexpr std::size_t kMaxNameBytes = 64;
constexpr std::string_view kForbiddenInNames = "\\/:*?\"<>|";

// "CON", "com1.txt"...: the devices of Windows, whatever follows the first point.
bool IsReservedName(std::string_view name) noexcept
{
    std::string_view stem = name.substr(0, name.find('.'));
    while (stem.ends_with(' '))
    {
        stem.remove_suffix(1);
    }
    if (stem.size() < 3 || stem.size() > 4)
    {
        return false;
    }
    // Not std::transform into the array: GCC 13 reports a false overflow of it in optimized builds.
    std::array<char, 4> upper{};
    for (std::size_t i = 0; i < upper.size() && i < stem.size(); ++i)
    {
        const char c = stem[i];
        upper[i] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    }
    const std::string_view text(upper.data(), stem.size());
    if (text.size() == 3)
    {
        return text == "CON" || text == "PRN" || text == "AUX" || text == "NUL";
    }
    return (text.starts_with("COM") || text.starts_with("LPT")) && text[3] >= '0' && text[3] <= '9';
}

} // namespace

std::optional<ProjectDescriptor> ProjectFile::Read(std::string_view text, std::string& error)
{
    if (!Utf8::IsValid(text))
    {
        error = "Project.rproject is not UTF-8";
        return std::nullopt;
    }
    const IniDocument document = IniDocument::Parse(text);
    const std::string versionText = document.Find(kSection, "FormatVersion").value_or(std::string());
    std::uint32_t version = 0;
    const char* const end = versionText.data() + versionText.size();
    const auto [parsed, result] = std::from_chars(versionText.data(), end, version);
    if (result != std::errc() || parsed != end || version == 0)
    {
        error = "Project.rproject has no valid FormatVersion";
        return std::nullopt;
    }
    if (version > kVersion)
    {
        error = "the project has format version " + versionText + ", newer than this engine reads";
        return std::nullopt;
    }
    ProjectDescriptor descriptor;
    descriptor.m_name = document.Find(kSection, "Name").value_or(std::string());
    if (!IsValidName(descriptor.m_name))
    {
        error = "Project.rproject has no valid Name";
        return std::nullopt;
    }
    descriptor.m_engineVersion = document.Find(kSection, "EngineVersion").value_or(std::string());
    return descriptor;
}

std::string ProjectFile::Write(const ProjectDescriptor& descriptor, std::string_view previous)
{
    IniDocument document = IniDocument::Parse(previous);
    document.Set(kSection, "FormatVersion", std::to_string(kVersion));
    document.Set(kSection, "Name", descriptor.m_name);
    if (descriptor.m_engineVersion.empty())
    {
        document.Remove(kSection, "EngineVersion");
    }
    else
    {
        document.Set(kSection, "EngineVersion", descriptor.m_engineVersion);
    }
    return document.ToText();
}

bool ProjectFile::IsValidName(std::string_view name) noexcept
{
    if (name.empty() || name.size() > kMaxNameBytes || !Utf8::IsValid(name))
    {
        return false;
    }
    if (name.front() == ' ' || name.front() == '.' || name.back() == ' ' || name.back() == '.')
    {
        return false;
    }
    const bool hasForbidden = std::any_of(name.begin(), name.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte < 0x20 || byte == 0x7F || kForbiddenInNames.find(c) != std::string_view::npos;
    });
    return !hasForbidden && !IsReservedName(name);
}

} // namespace reality::core
