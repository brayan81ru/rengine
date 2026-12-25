#pragma once

#include <cstdint>

namespace reality::engine
{

enum class GameSceneStatus : std::uint8_t
{
    Empty, // Nothing has been opened.
    Loading, // The scene or its prefabs. The previous one, if any, goes on meanwhile.
    Running,
    Failed, // The last one could not be opened, see GameScene::GetError. The previous one, if any, goes on.
};

} // namespace reality::engine
