#pragma once

#include <RealityRenderer/Renderer/SceneDebugView.h>

#include <cstdint>
#include <optional>

namespace reality::renderer
{

// How the scene of a frame is seen, apart from its camera: SceneProxy::view (Ticket E.19c). A game leaves the defaults.
struct SceneViewSettings
{
    // Of the scene, not of the camera: another value means that nothing of the previous frame is useful. SceneRenderer then
    // drops the previous camera and transforms, the HZB, the cached shadows and the history of the traced ones, even if some
    // objectId is the same in both scenes. The editor draws with it the scene and the previews of its documents in turns.
    std::uint64_t key = 0;

    // Instead of r.Mesh.Lod, with its meaning. Empty: the CVar.
    std::optional<std::int32_t> forcedLod{};

    // Instead of r.Debug.View. Empty: the CVar. Ignored in Shipping, like it.
    std::optional<SceneDebugView> debugView{};

    friend bool operator==(const SceneViewSettings&, const SceneViewSettings&) = default;
};

} // namespace reality::renderer
