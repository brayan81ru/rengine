#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace reality::engine
{

// A component of a type that is not registered, as it was in the file. See UnknownDataComponent.
struct UnknownComponentData
{
    std::string m_type; // ComponentTableData::m_type.
    std::vector<std::uint8_t> m_component; // Archive of an array with one element. See core::ArchiveElements.
};

} // namespace reality::engine
