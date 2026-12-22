#pragma once

#include <RealityCore/Math/Glm.h>

#include <string_view>

namespace reality::sandbox
{

// The name of the selected object, to write it over it.
struct SelectionLabel
{
    glm::dvec3 position{0.0}; // World space.
    std::string_view name; // Static lifetime.
};

} // namespace reality::sandbox
