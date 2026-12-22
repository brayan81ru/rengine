#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The space of a text, in pixels. See TextLayout.
struct TextMetrics
{
    glm::vec2 size{0.0f}; // The widest line, and the height of all of them: at least one, also if it is empty.
    glm::vec2 end{0.0f}; // Top left corner of where the next character would go, from the one of the text.
    std::uint32_t lineCount = 1;
};

} // namespace reality::renderer
