#pragma once

#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MaterialBlendMode.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Data of a whole material. See MaterialSection::Info.
struct MaterialInfo
{
    static constexpr std::uint32_t kFlagTwoSided = 1u << 0; // No back-face culling; the normal is flipped.
    static constexpr std::uint32_t kKnownFlags = kFlagTwoSided; // Reject files with any other.

    FileString m_shader; // Registered name, such as "Core_PBR". Not empty.
    MaterialBlendMode m_blendMode = MaterialBlendMode::Opaque; // Validate it before using it as an enum.
    std::uint32_t m_flags = 0;
    float m_alphaCutoff = 0.5f; // For Masked; 0.5 in the rest. Finite, not negative.
};

static_assert(sizeof(MaterialInfo) == 20);
static_assert(alignof(MaterialInfo) == 4);
static_assert(offsetof(MaterialInfo, m_blendMode) == 8);
static_assert(offsetof(MaterialInfo, m_flags) == 12);
static_assert(offsetof(MaterialInfo, m_alphaCutoff) == 16);
static_assert(std::is_trivially_copyable_v<MaterialInfo> && std::is_standard_layout_v<MaterialInfo>);

} // namespace reality::core
