#pragma once

#include "Material/MaterialMaster.h"

#include <RealityCore/Formats/AssetId.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
class MaterialView;
}

namespace reality::renderer
{

class MaterialPrograms;
class TextureResources;
struct MaterialProgram;

// Resolves a .rmat against its shader: names into places of a block, and options into a program. What does not fit is
// logged as a warning with id, see MaterialLibrary::Load.
//
// Pure, except for the programs that it requests. Threads: the Render Thread.
class MaterialFileReader
{
public:
    MaterialFileReader() = delete;

    // The defaults of the shader, opaque. registry: it must outlive the result. program: the one of its options, or nullptr
    // for the one of their default values.
    static MaterialMaster MakeMaster(const core::MaterialShaderRegistry& registry, MaterialPrograms& programs,
                                     const core::MaterialShaderDesc& shader, const MaterialProgram* program = nullptr);

    // view: without a parent. Nothing if its shader is not registered.
    static std::optional<MaterialMaster> ReadMaster(core::AssetId id, const core::MaterialView& view,
                                                    const core::MaterialShaderRegistry& registry,
                                                    MaterialPrograms& programs, const TextureResources& textures);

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
