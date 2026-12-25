#include <Project/ExportOutput.h>

#include <Project/ExportRecordFile.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <fstream>
#include <optional>
#include <set>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::cooker
{

namespace
{

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxRecordBytes = 32 * 1024 * 1024;

std::string Name(const fs::path& path)
{
    return core::Paths::ToUtf8(path).value_or("?");
}

bool Exists(const fs::path& path)
{
    std::error_code error;
    return fs::exists(fs::symlink_status(path, error));
}

bool IsDirectory(const fs::path& path) // Not a link to one.
{
    std::error_code error;
    return fs::symlink_status(path, error).type() == fs::file_type::directory;
}

// Whether path is directory or inside it. Both canonical; also where the file system ignores the case.
bool IsSameOrInside(const fs::path& path, const fs::path& directory)
{
    std::error_code error;
    for (fs::path current = path;; current = current.parent_path())
    {
        if (current == directory || fs::equivalent(current, directory, error))
        {
            return true;
        }
        if (current == current.parent_path())
        {
            return false;
        }
    }
}

std::optional<ExportRecord> ReadRecord(const fs::path& folder)
{
    const fs::path file = folder / ExportRecordFile::kFileName;
    std::error_code error;
    if (fs::symlink_status(file, error).type() != fs::file_type::regular || fs::file_size(file, error) > kMaxRecordBytes)
    {
        return std::nullopt;
    }
    const auto text = core::FileSystem::ReadText(file);
    return text ? ExportRecordFile::Read(*text) : std::nullopt;
}

bool IsIgnored(const fs::path& name)
{
    return name == ".DS_Store" || name == "Thumbs.db" || name == "desktop.ini";
}

// Empty if the folder is empty or has only what its record says; otherwise what is in the way.
std::string FindForeign(const fs::path& folder)
{
    std::error_code error;
    const std::optional<ExportRecord> record = ReadRecord(folder);
    std::set<std::string, std::less<>> known;
    if (record)
    {
        known.insert(record->m_files.begin(), record->m_files.end());
        known.emplace(ExportRecordFile::kFileName);
    }
    for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
    {
        const fs::file_type type = it->symlink_status(error).type();
        if (type == fs::file_type::directory || (type == fs::file_type::regular && IsIgnored(it->path().filename())))
        {
            continue;
        }
        const std::string relative = Name(it->path().lexically_relative(folder));
        if (!record)
        {
            return "\"" + Name(folder) + "\" has files and no " + std::string(ExportRecordFile::kFileName) +
                   ": it is not the output of an export";
        }
        if (type != fs::file_type::regular || !known.contains(relative))
        {
            return "\"" + relative + "\" in \"" + Name(folder) + "\" is not of an export: move it out of that folder";
        }
    }
    return error ? "\"" + Name(folder) + "\" cannot be read" : std::string();
}

// Deletes the files of the record of a previous export and the folders that are left empty.
void DeleteExport(const fs::path& folder)
{
    const std::optional<ExportRecord> record = ReadRecord(folder);
    if (!record)
    {
        return;
    }
    std::error_code error;
    for (const std::string& file : record->m_files)
    {
        if (const auto relative = core::Paths::FromUtf8(file))
        {
            // Never through a link that replaced one of its folders.
            const fs::path target = folder / *relative;
            if (IsSameOrInside(fs::weakly_canonical(target.parent_path(), error), fs::weakly_canonical(folder, error)))
            {
                fs::remove(target, error);
            }
        }
    }
    std::vector<fs::path> directories;
    bool hasOther = false;
    for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
    {
        if (it->symlink_status(error).type() == fs::file_type::directory)
        {
            directories.push_back(it->path());
        }
        else if (it->path().filename() != ExportRecordFile::kFileName)
        {
            if (IsIgnored(it->path().filename()))
            {
                directories.push_back(it->path()); // Removed with the folders.
            }
            else
            {
                hasOther = true;
            }
        }
    }
    // The deepest first. remove does nothing to a folder that is not empty.
    std::ranges::sort(directories, std::ranges::greater{});
    for (const fs::path& directory : directories)
    {
        fs::remove(directory, error);
    }
    if (!hasOther)
    {
        fs::remove(folder / ExportRecordFile::kFileName, error);
        fs::remove(folder, error);
    }
}

// A program that is running cannot be opened to write, and its folder could not be replaced as a whole.
std::string FindRunning(const fs::path& folder)
{
    const std::optional<ExportRecord> record = ReadRecord(folder);
    for (const std::string& file : record ? record->m_files : std::vector<std::string>())
    {
        const auto relative = core::Paths::FromUtf8(file);
        if (!relative || (relative->extension() != ".exe" && relative->extension() != ".dll"))
        {
            continue;
        }
        const fs::path target = folder / *relative;
        std::filebuf stream;
        if (Exists(target) && stream.open(target, std::ios::in | std::ios::out | std::ios::binary) == nullptr)
        {
            return "\"" + file + "\" is in use: close the game that was exported there";
        }
    }
    return {};
}

} // namespace

ExportOutput::ExportOutput(fs::path output, fs::path work)
    : m_output(std::move(output))
    , m_work(std::move(work))
{
}

ExportOutput::~ExportOutput()
{
    if (!m_isCommitted)
    {
        std::error_code error;
        fs::remove_all(m_work, error); // Ours: Open created it.
    }
}

std::unique_ptr<ExportOutput> ExportOutput::Open(const fs::path& output, const core::ProjectLayout& project,
                                                 std::string& error)
{
    std::error_code status;
    fs::path requested = fs::absolute(output, status).lexically_normal();
    if (!requested.has_filename())
    {
        requested = requested.parent_path(); // It ended with a separator.
    }
    const fs::file_type type = fs::symlink_status(requested, status).type();
    if (type != fs::file_type::not_found && type != fs::file_type::none && type != fs::file_type::directory)
    {
        error = "the output \"" + Name(requested) + "\" is not a folder, or is a link";
        return nullptr;
    }
    const fs::path canonical = fs::weakly_canonical(requested, status);
    if (status || canonical.empty() || canonical == canonical.root_path() || !canonical.has_filename())
    {
        error = "the output cannot be \"" + Name(requested) + "\"";
        return nullptr;
    }
    const fs::path root = fs::weakly_canonical(project.GetRoot(), status);
    if (IsSameOrInside(root, canonical))
    {
        error = "the output cannot be the project nor a folder that contains it";
        return nullptr;
    }
    const fs::path builds = fs::weakly_canonical(project.GetBuildDirectory(), status);
    const fs::path library = fs::weakly_canonical(project.GetLibraryDirectory(), status);
    if (IsSameOrInside(canonical, library) ||
        (IsSameOrInside(canonical, root) && (canonical == builds || !IsSameOrInside(canonical, builds))))
    {
        error = "inside of the project, the output must be a folder of Builds/";
        return nullptr;
    }

    fs::path work = canonical;
    work += ".reality-new";
    fs::path old = canonical;
    old += ".reality-old";
    // What an interrupted Commit left.
    if (IsDirectory(old) && ReadRecord(old))
    {
        if (!Exists(canonical))
        {
            fs::rename(old, canonical, status);
        }
        else
        {
            DeleteExport(old);
        }
    }
    if (Exists(old))
    {
        error = "\"" + Name(old) + "\" is in the way and has files that are not of an export";
        return nullptr;
    }
    if (Exists(canonical))
    {
        error = FindForeign(canonical);
        if (!error.empty())
        {
            return nullptr;
        }
    }
    if (Exists(work))
    {
        if (!IsDirectory(work) || (!ReadRecord(work) && !fs::is_empty(work, status)))
        {
            error = "\"" + Name(work) + "\" is in the way and is not of an export";
            return nullptr;
        }
        fs::remove_all(work, status);
        if (status)
        {
            error = "\"" + Name(work) + "\" is in use: " + status.message();
            return nullptr;
        }
    }
    if (!core::FileSystem::CreateDirectories(work))
    {
        error = "cannot create \"" + Name(work) + "\"";
        return nullptr;
    }
    std::unique_ptr<ExportOutput> result(new ExportOutput(canonical, work));
    const ExportRecord incomplete{false, "-", "-", "-", "-", {}};
    if (!core::FileSystem::WriteText(work / ExportRecordFile::kFileName, ExportRecordFile::Write(incomplete)))
    {
        error = "cannot write in \"" + Name(work) + "\"";
        return nullptr;
    }
    return result;
}

std::string ExportOutput::Commit(ExportRecord record)
{
    record.m_isComplete = true;
    std::ranges::sort(record.m_files);
    if (!core::FileSystem::WriteText(m_work / ExportRecordFile::kFileName, ExportRecordFile::Write(record)))
    {
        return "cannot write the record of the export";
    }
    fs::path old = m_output;
    old += ".reality-old";
    std::error_code error;
    const bool hasPrevious = Exists(m_output);
    if (hasPrevious)
    {
        if (std::string reason = FindForeign(m_output); !reason.empty())
        {
            return reason;
        }
        if (std::string reason = FindRunning(m_output); !reason.empty())
        {
            return reason;
        }
        fs::rename(m_output, old, error);
        if (error)
        {
            return "the previous export cannot be replaced, a program may be using it: " + error.message();
        }
    }
    fs::rename(m_work, m_output, error);
    if (error)
    {
        const std::string reason = error.message();
        if (hasPrevious)
        {
            fs::rename(old, m_output, error);
        }
        return "the export cannot be moved to the output: " + reason;
    }
    m_isCommitted = true;
    if (hasPrevious)
    {
        // An empty previous output has no record.
        ReadRecord(old) ? DeleteExport(old) : static_cast<void>(fs::remove(old, error));
    }
    return {};
}

} // namespace reality::cooker
