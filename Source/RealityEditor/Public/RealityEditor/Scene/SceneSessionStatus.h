#pragma once

#include <cstdint>

namespace reality::editor
{

// See SceneSession.
enum class SceneSessionStatus : std::uint8_t
{
    Ready,
    Opening, // Waiting for the prefabs of the new scene. The previous one is still there.
    Failed, // The last Open failed, see GetError. The previous scene is still there.
};

} // namespace reality::editor
