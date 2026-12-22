#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace reality::engine
{

// All the components of one type in a file. See SceneData.
//
// They are together in an archive of their own because an archive has one type for each property: this is how a file
// can hold types that SceneData does not know, and how one that no longer exists can be skipped. And with a single
// copy of the schema of the type.
struct ComponentTableData
{
    std::string m_type; // ComponentType::m_name.
    std::vector<std::uint32_t> m_entities; // Positions in SceneData::m_entities, strictly increasing. Not empty.
    std::vector<std::uint8_t> m_components; // Archive of a std::vector<T>, with one element for each entity.
};

} // namespace reality::engine
