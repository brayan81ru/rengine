#pragma once

#include <RealityCore/Material/MaterialEntryCode.h>
#include <RealityCore/Material/MaterialShaderDesc.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{

class MaterialShaderRegistry;
class MaterialView;

// The shader of a master material made from a graph: its description, as the ones of MaterialShaderRegistry, and its
// compiled code. The cooker makes it, a .rmat carries it (MaterialSection::Program) and the renderer uses it.
//
// The registry stays frozen: these come and go with their assets. Their bases are those of the registry.
//
// A value type. Threads: the description is immutable and shared.
struct GeneratedMaterialShader
{
    static constexpr std::string_view kPathPrefix = "Generated/"; // No folder of Shaders/ may have this name.

    // m_name: the asset path of the master, "Materials/Brick.rmat". m_shader: MakePath. It has no options. Not null. That
    // of a file has no metadata, which is only for tools.
    std::shared_ptr<const MaterialShaderDesc> m_desc{};
    std::vector<MaterialEntryCode> m_entries{}; // By increasing entry point.

    // "Generated/<16 hexadecimal digits>". Code that changes has another path, so nothing that is cached by path, such as
    // rendercore::ShaderLibrary, can mix two versions.
    static std::string MakePath(std::uint64_t codeHash);
    static std::uint64_t HashCode(std::span<const MaterialEntryCode> entries) noexcept; // MaterialProgramInfo::m_codeHash.

    // Whether the name of a shader is that of a generated one: an asset path that ends in ".rmat".
    static bool IsGeneratedName(std::string_view shader) noexcept;

    // From a master, copying the code. Empty, with the reason in error, if the file has no program, its base is not
    // registered, the description breaks a rule of MaterialShaderRegistry::IsValid, or an entry point of the base is
    // missing. The SPIR-V itself is checked by ShaderLibrary.
    static std::optional<GeneratedMaterialShader> Read(const MaterialView& material, const MaterialShaderRegistry& shaders,
                                                       std::string& error);
};

} // namespace reality::core
