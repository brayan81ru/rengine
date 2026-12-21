#pragma once

#include <cstdint>
#include <string>

namespace reality::core
{

// One named value of a reflected enum. Files store the number, so it must never change.
struct EnumValue
{
    std::string m_name;
    std::int64_t m_value = 0; // Values of std::uint64_t enums are reinterpreted as signed.
};

} // namespace reality::core
