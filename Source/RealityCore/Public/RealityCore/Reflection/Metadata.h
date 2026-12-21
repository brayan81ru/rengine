#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <variant>

namespace reality::core
{

// Free-form annotation of a type or property for tools: "Min", "Unit", "Tooltip"...
// It never affects serialization.
using MetadataValue = std::variant<bool, std::int64_t, double, std::string>;

using Metadata = std::map<std::string, MetadataValue, std::less<>>;

} // namespace reality::core
