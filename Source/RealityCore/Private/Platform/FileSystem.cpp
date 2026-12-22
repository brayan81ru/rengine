#include <RealityCore/Platform/FileSystem.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformFile.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <fstream>
#include <system_error>

namespace reality::core
{
namespace
{

// Container is a contiguous, resizable container of one-byte elements.
template <class Container>
std::optional<Container> ReadWhole(const std::filesystem::path& path)
{
    // Some standard libraries can open a directory as a stream, with a bogus size.
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        return std::nullopt;
    }

    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = stream ? static_cast<std::streamoff>(stream.tellg()) : -1;
    if (size < 0 || !stream.seekg(0))
    {
        return std::nullopt;
    }

    Container content;
    content.resize(static_cast<std::size_t>(size));
    if (size > 0 && !stream.read(reinterpret_cast<char*>(content.data()), size))
    {
        return std::nullopt;
    }
    return content;
}

// Unique among processes and threads, and independent of the target name, which may already be as
// long as the file system allows. The clock separates leftovers of a recycled process id.
std::filesystem::path MakeTemporaryName()
{
    static std::atomic<std::uint32_t> nextIndex{0};
    const std::string name = std::format(".reality-{}-{}-{}.tmp", PlatformFile::CurrentProcessId(),
                                         nextIndex.fetch_add(1, std::memory_order_relaxed),
                                         std::chrono::steady_clock::now().time_since_epoch().count());
    return Paths::FromUtf8(name).value();
}

bool WriteAtomically(const std::filesystem::path& path, std::span<const std::byte> data)
{
    if (!path.has_filename())
    {
        return false;
    }

    // Replace what a symbolic link points to, not the link.
    std::error_code error;
    std::filesystem::path target = path;
    if (std::filesystem::is_symlink(path, error))
    {
        target = std::filesystem::canonical(path, error);
        if (error)
        {
            return false;
        }
    }

    // Renaming over a device or a pipe would destroy it.
    const std::filesystem::file_status status = std::filesystem::status(target, error);
    if (std::filesystem::exists(status) && !std::filesystem::is_regular_file(status))
    {
        return false;
    }

    const std::filesystem::path temporary = target.parent_path() / MakeTemporaryName();
    if (!PlatformFile::WriteNewFile(temporary, data, target))
    {
        return false;
    }
    if (!PlatformFile::RenameOver(temporary, target))
    {
        std::filesystem::remove(temporary, error);
        return false;
    }
    return true;
}

} // namespace

std::optional<std::vector<std::byte>> FileSystem::ReadBinary(const std::filesystem::path& path)
{
    return ReadWhole<std::vector<std::byte>>(path);
}

std::optional<std::string> FileSystem::ReadText(const std::filesystem::path& path)
{
    return ReadWhole<std::string>(path);
}

bool FileSystem::ReadExact(const std::filesystem::path& path, std::span<std::byte> output)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        return false;
    }

    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = stream ? static_cast<std::streamoff>(stream.tellg()) : -1;
    if (size < 0 || static_cast<std::uint64_t>(size) != output.size() || !stream.seekg(0))
    {
        return false;
    }
    return size == 0 || static_cast<bool>(stream.read(reinterpret_cast<char*>(output.data()), size));
}

bool FileSystem::CreateDirectories(const std::filesystem::path& path)
{
    std::error_code error;
    std::filesystem::create_directories(path, error);
    // The result of create_directories is false for an existing directory too.
    return std::filesystem::is_directory(path, error);
}

bool FileSystem::WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data)
{
    return WriteAtomically(path, data);
}

bool FileSystem::WriteText(const std::filesystem::path& path, std::string_view text)
{
    return WriteAtomically(path, std::as_bytes(std::span(text.data(), text.size())));
}

} // namespace reality::core
