#pragma once

#include <RealityRenderCore/Shaders/IShaderSource.h>

#include <filesystem>

namespace reality::rendercore
{

// Loose SPIR-V files, as cmake/CompileShaders.cmake writes them: "<root>/<ShaderKey::ToString>.spv".
//
// Threads: safe from any thread. It keeps no state other than the root.
class ShaderDirectory final : public IShaderSource
{
public:
    // root: the Shaders/ folder next to the executable. It is not checked until something is loaded.
    explicit ShaderDirectory(std::filesystem::path root);

    // Empty if the key has no entry, or its path is empty, absolute, not valid UTF-8, or has '\\', ':' or "..".
    std::filesystem::path GetFile(const ShaderKey& key) const;

    // The error has the full path of the file.
    bool Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const override;

private:
    std::filesystem::path m_root;
};

} // namespace reality::rendercore
