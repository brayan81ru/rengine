#pragma once

#include <cstdint>
#include <string>

namespace reality::assetmeta
{

// A value that a material gives to a static option of its shader (core::MaterialOptionDesc).
struct MaterialSourceOption
{
    std::string m_name{};
    std::uint32_t m_value = 0;

    friend bool operator==(const MaterialSourceOption&, const MaterialSourceOption&) = default;
};

} // namespace reality::assetmeta
