#pragma once

#include <cstdint>

namespace reality::renderer
{

// A program of MaterialPrograms. The values are consecutive from 0, so passes use them as an index.
enum class MaterialProgramId : std::uint32_t
{
    Fallback = 0, // A flat grey dielectric that reads no parameter. Always ready.
};

} // namespace reality::renderer
