#pragma once

#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A texture that a generated shader declares, also if the material does not assign it. See
// MaterialSection::ProgramTextures. Sorted by name, in byte order, without repeated names.
struct MaterialProgramTexture
{
    FileString m_name; // Not empty.
    std::uint32_t m_usage = 0; // MaterialTextureUsage. Validate it before using it as an enum.
    float m_defaultValue[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // Finite. As in MaterialTextureDesc.
};

static_assert(sizeof(MaterialProgramTexture) == 28);
static_assert(alignof(MaterialProgramTexture) == 4);
static_assert(offsetof(MaterialProgramTexture, m_usage) == 8);
static_assert(offsetof(MaterialProgramTexture, m_defaultValue) == 12);
static_assert(std::is_trivially_copyable_v<MaterialProgramTexture> &&
              std::is_standard_layout_v<MaterialProgramTexture>);

} // namespace reality::core
