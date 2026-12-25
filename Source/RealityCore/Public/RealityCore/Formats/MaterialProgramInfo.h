#pragma once

#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// The shader that a material graph generated, inside of the .rmat of its master. See MaterialSection::Program.
//
// MaterialInfo::m_shader is then the asset path of this file, which no registered shader can have. An instance has the
// same name and no program: it is that of its master.
struct MaterialProgramInfo
{
    // Of what the SPIR-V takes for granted: the bindings of the scene, the blocks of the materials (MaterialLayout) and what
    // the passes write. Increase it when one of them changes: a file with another value is UnsupportedVersion, and has to
    // be cooked again. Without it, old code would read the new buffers.
    static constexpr std::uint32_t kInterfaceVersion = 1;

    // Of all the entries: stage, entry point and SPIR-V. Not zero. Two programs with the same hash are the same code.
    std::uint64_t m_codeHash = 0;
    FileString m_shaderBase; // ShaderBaseDesc::m_name. Not empty.
    FileString m_rayColorFactor; // As in MaterialShaderDesc. May be empty.
    FileString m_rayColorTexture; // Same.
    std::uint32_t m_interfaceVersion = kInterfaceVersion;
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(MaterialProgramInfo) == 40);
static_assert(alignof(MaterialProgramInfo) == 8);
static_assert(offsetof(MaterialProgramInfo, m_shaderBase) == 8);
static_assert(offsetof(MaterialProgramInfo, m_rayColorFactor) == 16);
static_assert(offsetof(MaterialProgramInfo, m_rayColorTexture) == 24);
static_assert(offsetof(MaterialProgramInfo, m_interfaceVersion) == 32);
static_assert(offsetof(MaterialProgramInfo, m_reserved) == 36);
static_assert(std::is_trivially_copyable_v<MaterialProgramInfo> && std::is_standard_layout_v<MaterialProgramInfo>);

} // namespace reality::core
