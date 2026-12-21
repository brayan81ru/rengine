#include <RealityCore/Platform/FileSystem.h>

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

} // namespace

std::optional<std::vector<std::byte>> FileSystem::ReadBinary(const std::filesystem::path& path)
{
    return ReadWhole<std::vector<std::byte>>(path);
}

std::optional<std::string> FileSystem::ReadText(const std::filesystem::path& path)
{
    return ReadWhole<std::string>(path);
}

bool FileSystem::WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data)
{
    return WriteText(path, std::string_view(reinterpret_cast<const char*>(data.data()), data.size()));
}

bool FileSystem::WriteText(const std::filesystem::path& path, std::string_view text)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
    {
        return false;
    }
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.close();
    return !stream.fail();
}

} // namespace reality::core
