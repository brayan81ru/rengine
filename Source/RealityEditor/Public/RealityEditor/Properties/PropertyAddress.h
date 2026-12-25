#pragma once

#include <string>

namespace reality::editor
{

// Where a value is inside of a PropertyObject.
struct PropertyAddress
{
    // ComponentType::m_name, or "TransformComponent". For the CVars, the name of the CVar.
    std::string m_component{};

    // A core::PropertyPath: "Local.Position". Empty: the whole component, or the CVar.
    std::string m_path{};

    friend bool operator==(const PropertyAddress&, const PropertyAddress&) = default;
};

} // namespace reality::editor
