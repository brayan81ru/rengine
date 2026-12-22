#include <Shader/ShaderLayoutGenerator.h>

#include <Shader/ShaderLayoutHeader.h>
#include <Shader/ShaderLayoutReflector.h>
#include <Shader/ShaderToolRunner.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <system_error>
#include <vector>

namespace reality::cooker
{

namespace
{

// Far above any shader: rejects a wrong input before it is read.
constexpr std::uintmax_t kMaxSpirvBytes = 64u * 1024u * 1024u;

std::optional<std::vector<ShaderStructLayout>> Read(const std::filesystem::path& shader, const ShaderTools& tools,
                                                    std::string& error)
{
    const std::optional<std::string> name = core::Paths::ToUtf8(shader);
    std::error_code sizeError;
    const std::uintmax_t bytes = std::filesystem::file_size(shader, sizeError);
    if (!name || sizeError || bytes == 0 || bytes > kMaxSpirvBytes || bytes % sizeof(std::uint32_t) != 0)
    {
        error = name.value_or("an input") + " is not a SPIR-V file";
        return std::nullopt;
    }
    if (!ShaderToolRunner::RunOnFile(tools.validator, {"--target-env", tools.targetEnvironment}, shader,
                                     tools.timeout, error))
    {
        return std::nullopt;
    }
    const std::optional<std::vector<std::byte>> code = core::FileSystem::ReadBinary(shader);
    if (!code)
    {
        error = "cannot read " + *name;
        return std::nullopt;
    }
    return ShaderLayoutReflector::Reflect(*code, error);
}

} // namespace

bool ShaderLayoutGenerator::Generate(const ShaderLayoutRequest& request, const ShaderTools& tools,
                                     std::string& error)
{
    // By name, so that the header does not depend on the order of the inputs.
    std::map<std::string, ShaderStructLayout> structs;
    for (const std::filesystem::path& shader : request.shaders)
    {
        std::optional<std::vector<ShaderStructLayout>> layouts = Read(shader, tools, error);
        if (!layouts)
        {
            return false;
        }
        for (ShaderStructLayout& layout : *layouts)
        {
            const auto [at, isNew] = structs.try_emplace(layout.name, layout);
            if (!isNew && at->second != layout)
            {
                error = "Shaders/" + request.name + ".hlsl: \"" + layout.name +
                        "\" has different layouts in its entry points, permutations or buffer kinds";
                return false;
            }
        }
    }
    std::vector<ShaderStructLayout> sorted;
    for (auto& [name, layout] : structs)
    {
        sorted.push_back(std::move(layout));
    }

    const std::string header = ShaderLayoutHeader::Write(request.name, sorted);
    if (!core::FileSystem::CreateDirectories(request.header.parent_path()) ||
        !core::FileSystem::CreateDirectories(request.stamp.parent_path()))
    {
        error = "cannot create the folders of the header of " + request.name;
        return false;
    }
    // Untouched if it does not change, so that the C++ that includes it is not compiled again.
    if (core::FileSystem::ReadText(request.header) != header &&
        !core::FileSystem::WriteText(request.header, header))
    {
        error = "cannot write the header of " + request.name;
        return false;
    }
    if (!core::FileSystem::WriteText(request.stamp, ""))
    {
        error = "cannot write the stamp of " + request.name;
        return false;
    }
    return true;
}

} // namespace reality::cooker
