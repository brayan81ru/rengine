#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace reality::cooker
{

// What identifies a material slot of a model across imports. The order of the materials in the file does not matter,
// except between materials of the same name.
struct ImportSlotKey
{
    std::optional<std::string> name{}; // Of the source material. Empty result: the primitives without material.
    std::uint32_t occurrence = 0; // Among the materials of the file with that name, in file order.

    bool operator==(const ImportSlotKey&) const = default;
};

} // namespace reality::cooker
