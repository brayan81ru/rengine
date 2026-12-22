#pragma once

#include <RealityRenderCore/Shaders/ShaderDefine.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::rendercore
{

// Which variant of a shader: the macros it was compiled with. Empty for a shader without variants.
//
// Variants are compiled offline, so only the ones that the build lists exist. All the macros of a shader must
// be set, also the ones with value 0: a missing macro is another variant, not a default.
class ShaderPermutation
{
public:
    // Adds the macro, or changes its value. name must be an HLSL identifier (asserted).
    ShaderPermutation& Set(std::string_view name, std::uint32_t value);

    // Sorted by name, in byte order, whatever the order of the calls to Set.
    std::span<const ShaderDefine> GetDefines() const noexcept { return m_defines; }

    bool IsEmpty() const noexcept { return m_defines.empty(); }

    // Its part of the name of the file, such as "FOG-1.QUALITY-2". Empty if there are no macros. Identifiers
    // have neither '-' nor '.', so different permutations never give the same text.
    std::string ToString() const;

    bool operator==(const ShaderPermutation&) const = default;

private:
    std::vector<ShaderDefine> m_defines;
};

} // namespace reality::rendercore
