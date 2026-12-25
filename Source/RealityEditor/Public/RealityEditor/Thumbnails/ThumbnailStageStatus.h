#pragma once

#include <cstdint>

namespace reality::editor
{

// How far a ThumbnailStage is with its asset.
enum class ThumbnailStageStatus : std::uint8_t
{
    Empty, // There is no asset.
    Loading, // Something that it shows is not in the renderer yet.
    Complete, // Everything is in this frame.
    Failed, // The asset, or something that it uses, cannot be loaded, or there is no way to draw it.
};

} // namespace reality::editor
