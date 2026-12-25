#pragma once

#include <string_view>

namespace reality::core
{

// Keys of NodeType::m_metadata and PinDesc::m_metadata, all with string values, for the tools that show graphs. The
// properties of a node, and the constants of its inputs, use those of PropertyMetadata, as any other value.
//
// Stateless.
struct NodeMetadata
{
    NodeMetadata() = delete;

    // Of node types and pins. Without it, the name is shown.
    static constexpr std::string_view kDisplayName = "DisplayName";
    static constexpr std::string_view kTooltip = "Tooltip";

    // Of node types.
    static constexpr std::string_view kCategory = "Category"; // With '/' for the submenus: "Math/Trigonometry".
    static constexpr std::string_view kKeywords = "Keywords"; // Other words that find it, separated by spaces.

    // The types of one operation for several types of values, such as "Math.Add.Float" and "Math.Add.Float3", share the
    // family "Math.Add". A menu shows one entry for each family, and a node can change to another variant of its own.
    static constexpr std::string_view kFamily = "Family";
    static constexpr std::string_view kVariant = "Variant"; // What tells it apart inside of the family: "Float3".
};

} // namespace reality::core
