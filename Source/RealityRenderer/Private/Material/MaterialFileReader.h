#pragma once

#include "Material/MaterialMaster.h"

#include <RealityCore/Formats/AssetId.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
class MaterialView;
struct GeneratedMaterialShader;
}

namespace reality::rendercore
{
class GeneratedShaderSource;
}

namespace reality::renderer
{

class MaterialPrograms;
class TextureResources;
struct MaterialProgram;

// Resolves a .rmat against its shader: names into places of a block, and options into a program. What does not fit is
// logged as a warning with id, see MaterialLibrary::Load.
//
// Pure, except for the programs that it requests and the shaders that it adds to their source. Threads: the Render Thread.
class MaterialFileReader
{
public:
    MaterialFileReader() = delete;

    // Gives the code of a generated shader to its source and returns its description. Before anything asks for a pipeline
    // of it, because rendercore::ShaderLibrary remembers the failures. Again with the same code: nothing.
    static std::shared_ptr<const core::MaterialShaderDesc> AddCode(core::GeneratedMaterialShader program,
                                                                   rendercore::GeneratedShaderSource& generated);

    // The defaults of the shader, opaque. shader: not null. isGenerated: it is not of the registry. program: the one of its
    // options, or nullptr for the one of their default values.
    static MaterialMaster MakeMaster(const core::MaterialShaderRegistry& registry, MaterialPrograms& programs,
                                     std::shared_ptr<const core::MaterialShaderDesc> shader, bool isGenerated = false,
                                     const MaterialProgram* program = nullptr);

    // view: without a parent. Its shader is the one that it brings, which is added to generated, or the one that it names of
    // the registry, which must outlive the result. Nothing, logged, if there is none or it cannot be used.
    static std::optional<MaterialMaster> ReadMaster(core::AssetId id, const core::MaterialView& view,
                                                    const core::MaterialShaderRegistry& registry,
                                                    MaterialPrograms& programs,
                                                    rendercore::GeneratedShaderSource& generated,
                                                    const TextureResources& textures);

    // The block of an instance: the one of master with its own values on top.
    // isGiven: which parameters of the shader the file has, by index. Replaced.
    static std::vector<std::byte> ReadInstance(core::AssetId id, const core::MaterialView& view,
                                               const core::MaterialShaderRegistry& registry,
                                               const MaterialMaster& master, const TextureResources& textures,
                                               std::vector<bool>& isGiven);

    // Of core::MaterialShaderDesc::m_parameters. Its size if there is no such name.
    static std::size_t FindParameter(const core::MaterialShaderDesc& shader, std::string_view name) noexcept;

    // The bytes of a parameter in a block of the master.
    static std::span<std::byte> GetParameter(const MaterialMaster& master, std::size_t index,
                                             std::span<std::byte> block);
};

} // namespace reality::renderer
