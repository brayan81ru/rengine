#include <Project/ExportRecordFile.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <set>
#include <system_error>

namespace reality::cooker
{

namespace
{

// A relative path that stays in its folder, on every platform.
bool IsSafePath(std::string_view path) noexcept
{
    if (path.empty() || path.find_first_of(std::string_view("\\:\r\0", 4)) != std::string_view::npos)
    {
        return false;
    }
    std::size_t start = 0;
    while (true)
    {
        const std::size_t end = std::min(path.find('/', start), path.size());
        const std::string_view component = path.substr(start, end - start);
        // Windows drops the points and spaces at the end of a name, so ".. " would leave the folder too.
        if (component.empty() || component.back() == '.' || component.back() == ' ')
        {
            return false;
        }
        if (end == path.size())
        {
            return true;
        }
        start = end + 1;
    }
}

// The next line without its '\n'. false at the end, or if it has no ending.
bool TakeLine(std::string_view& text, std::string_view& line) noexcept
{
    const std::size_t end = text.find('\n');
    if (end == std::string_view::npos)
    {
        return false;
    }
    line = text.substr(0, end);
    text.remove_prefix(end + 1);
    return true;
}

bool TakeValue(std::string_view& text, std::string_view key, std::string& value)
{
    std::string_view line;
    if (!TakeLine(text, line) || !line.starts_with(key) || line.size() <= key.size() || line[key.size()] != ' ')
    {
        return false;
    }
    value = line.substr(key.size() + 1);
    return true;
}

} // namespace

std::optional<ExportRecord> ExportRecordFile::Read(std::string_view text)
{
    std::string_view header;
    if (!TakeLine(text, header) || header != "RealityExport " + std::to_string(kVersion))
    {
        return std::nullopt;
    }
    ExportRecord record;
    std::string state;
    std::string count;
    if (!TakeValue(text, "state", state) || (state != "complete" && state != "incomplete") ||
        !TakeValue(text, "project", record.m_project) || !TakeValue(text, "profile", record.m_profile) ||
        !TakeValue(text, "platform", record.m_platform) || !TakeValue(text, "engine", record.m_engineVersion) ||
        !TakeValue(text, "files", count))
    {
        return std::nullopt;
    }
    record.m_isComplete = state == "complete";
    std::size_t expected = 0;
    const auto parsed = std::from_chars(count.data(), count.data() + count.size(), expected);
    if (parsed.ec != std::errc() || parsed.ptr != count.data() + count.size())
    {
        return std::nullopt;
    }
    std::set<std::string_view> seen;
    std::string_view line;
    while (TakeLine(text, line))
    {
        if (!IsSafePath(line) || !seen.insert(line).second)
        {
            return std::nullopt;
        }
        record.m_files.emplace_back(line);
    }
    if (!text.empty() || record.m_files.size() != expected)
    {
        return std::nullopt;
    }
    return record;
}

std::string ExportRecordFile::Write(const ExportRecord& record)
{
    std::string text = "RealityExport " + std::to_string(kVersion) + "\nstate " +
                       (record.m_isComplete ? "complete" : "incomplete") + "\nproject " + record.m_project +
                       "\nprofile " + record.m_profile + "\nplatform " + record.m_platform + "\nengine " +
                       record.m_engineVersion + "\nfiles " + std::to_string(record.m_files.size()) + "\n";
    for (const std::string& file : record.m_files)
    {
        text += file + "\n";
    }
    return text;
}

} // namespace reality::cooker
