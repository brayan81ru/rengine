#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace reality::assetmeta
{

// A value that a MaterialSource gives to a parameter of its shader.
struct MaterialSourceParameter
{
    std::string m_name{};
    std::array<float, 4> m_value{}; // Finite, without -0. What is beyond m_count is zero.
    std::uint32_t m_count = 1; // 1 to 4. Whether it is the one of the shader is for MaterialResolver.

    friend bool operator==(const MaterialSourceParameter&, const MaterialSourceParameter&) = default;
};

} // namespace reality::assetmeta
