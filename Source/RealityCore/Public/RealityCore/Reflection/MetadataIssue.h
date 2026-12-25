#pragma once

#include <string>

namespace reality::core
{

// A mistake in the metadata of a type. See MetadataValidator.
struct MetadataIssue
{
    std::string m_type;
    std::string m_property; // Empty if it is of the type itself.
    std::string m_key; // Empty if it is not about one.
    std::string m_message;
};

} // namespace reality::core
