#pragma once

#include <cstdint>

namespace reality::core
{

// Ordered from the most to the least urgent.
enum class TaskPriority : std::uint8_t
{
    Normal, // Short work that the current frame may be waiting for.
    Background, // Long work: file access, decompression, pipeline creation.
};

} // namespace reality::core
