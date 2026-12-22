#include <RealityRenderCore/Shaders/ShaderDirectory.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <optional>
#include <string_view>
#include <utility>

namespace reality::rendercore
{

ShaderDirectory::ShaderDirectory(std::filesystem::path root)
    : m_root(std::move(root))
{
}

std::filesystem::path ShaderDirectory::GetFile(const ShaderKey& key) const
{
    // The entry is part of the name of the file too: it must not leave the folder of the path.
    // ':' is rejected everywhere: on Windows it names a drive or a stream, and a key must not depend on that.
    constexpr std::string_view kSeparators = "/\\:";
    if (key.entry.empty() || key.entry.find_first_of(kSeparators) != std::string::npos || key.path.empty() ||
        key.path.find_first_of("\\:") != std::string::npos || key.path.find("..") != std::string::npos)
    {
        return {};
    }
    // FromUtf8 rejects text that is not valid UTF-8.
    const std::optional<std::filesystem::path> relative = core::Paths::FromUtf8(key.path);
    const std::optional<std::filesystem::path> name = core::Paths::FromUtf8(key.ToString() + ".spv");
    // A root name or directory, such as "C:" or "/", would replace the root when joined.
    if (!relative || !name || relative->has_root_path())
    {
        return {};
    }
    return m_root / *name;
}

bool ShaderDirectory::Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const
{
    const std::filesystem::path file = GetFile(key);
    if (file.empty())
    {
        error = "\"" + key.path + "\" with the entry \"" + key.entry + "\" is not a valid shader path";
        return false;
    }
    std::optional<std::vector<std::byte>> data = core::FileSystem::ReadBinary(file);
    if (!data)
    {
        error = "cannot read " + core::Paths::ToUtf8(file).value_or("a file whose name is not valid Unicode");
        return false;
    }
    spirv = std::move(*data);
    return true;
}

} // namespace reality::rendercore
