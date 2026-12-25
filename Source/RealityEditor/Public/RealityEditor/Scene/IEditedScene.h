#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <cstdint>

namespace reality::engine
{
struct RenderMeshInfo;
struct SceneContext;
}

namespace reality::editor
{

// The scene that the editing tools work on. SceneSession implements it; the tests, with a World and nothing else.
//
// Keep the interface, never what it returns: the World may be another one in the next frame.
// Threads: the Game Thread.
class IEditedScene
{
public:
    virtual ~IEditedScene() = default;

    IEditedScene(const IEditedScene&) = delete;
    IEditedScene& operator=(const IEditedScene&) = delete;

    virtual engine::SceneContext GetContext() noexcept = 0;

    // Changes with every new World. See SceneSession::GetGeneration.
    virtual std::uint64_t GetGeneration() const noexcept = 0;

    // Bounds and slots of a mesh that is being drawn. nullptr while it loads, if it failed or if nobody uses it. Valid
    // during the frame.
    virtual const engine::RenderMeshInfo* FindMesh(core::AssetId mesh) const = 0;

    // Whether the current scene has content that is in no file, such as a recovery copy: it starts as modified.
    virtual bool IsRecovered() const noexcept { return false; }

protected:
    IEditedScene() = default;
};

} // namespace reality::editor
