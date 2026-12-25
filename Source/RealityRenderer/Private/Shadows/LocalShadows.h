#pragma once

#include "Resources/DynamicBuffer.h"
#include "ShaderTypes/LocalShadowData.h"
#include "ShaderTypes/LocalShadowFaceData.h"
#include "Shadows/LocalShadowCache.h"
#include "Shadows/LocalShadowMover.h"
#include "Shadows/LocalShadowPlanner.h"
#include "Shadows/LocalShadowView.h"
#include "Shadows/ShadowAtlas.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class ClusterCulling;
class InstanceCulling;
class ShadowCeilingPass;
class ShadowDepthPass;
struct LocalShadowSettings;
struct LocalShadowsInputs;
struct RendererContext;
struct ShadowFilterSettings;

// The shadow maps of the point and spot lights: LocalShadowPlanner says which lights have one, LocalShadowCache which faces are
// drawn, and this class draws them and leaves them ready to be read. In this order, so that each slice changes of state as
// few times as possible:
//
//   1. Static:   for each face, culling -> clear its tiles -> draw in both.
//   2. Copies:   the rectangles that Movable restores, all of them in one pass for each page.
//   3. Movable and Direct: for each face, culling -> (Direct: clear) -> draw in both.
//   4. With PCSS, the ceilings of what has changed.
//   5. The upload of the two buffers.
//
// Each face has its own culling in the GPU, with CullingView::ForPunctualShadow: the level of detail comes from the distance to
// the light and from its texels, so it is the same in all the faces, there are no gaps between them, and what is kept is
// right wherever the camera is. The wide tile takes the lists of the same culling, whose frustum is the one of that tile,
// because it sees a bit more.
//
// Ownership: SceneRenderer. Lifetime: everything given to Create must outlive it. Threads: the Render Thread.
class LocalShadows
{
public:
    // Of the last frame.
    struct Stats
    {
        std::uint32_t lights = 0; // With a map to read.
        std::uint32_t staticFaces = 0; // Drawn. 0 while nothing changes.
        std::uint32_t movableFaces = 0; // Drawn: Movable and Direct.
        std::uint32_t waitingLights = 0; // In the view, and left for another frame: LocalShadowCache::GetWaitingCount.
        std::uint32_t usedAtlasPercent = 0;

        bool operator==(const Stats&) const = default;
    };

    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<LocalShadows> Create(const RendererContext& context, InstanceCulling& instanceCulling,
                                                ClusterCulling& clusterCulling, ShadowDepthPass& depthPass);

    ~LocalShadows();

    LocalShadows(const LocalShadows&) = delete;
    LocalShadows& operator=(const LocalShadows&) = delete;

    // Once for each graph, after ShadowDepthPass::Update and before LightGrid::AddPasses, which needs the result. It reads
    // the CVars. Always a valid view.
    LocalShadowView AddPasses(rendercore::RenderGraph& graph, const LocalShadowsInputs& inputs);

    // See LocalShadowCache. With the same rules as CascadedShadows::Invalidate.
    void Invalidate() noexcept { m_cache.Invalidate(); }

    // Another scene, whose lights may have the same ids: no old map is read, not even until the new ones are drawn.
    void Reset() noexcept
    {
        m_cache.Reset();
        m_planner.Reset();
    }

    const Stats& GetStats() const noexcept { return m_stats; }

private:
    LocalShadows(const RendererContext& context, InstanceCulling& instanceCulling, ClusterCulling& clusterCulling,
                 ShadowDepthPass& depthPass) noexcept;

    // Of an atlas that exists. They fill the statistics too.
    void AddMaps(rendercore::RenderGraph& graph, const LocalShadowsInputs& inputs, const LocalShadowSettings& settings,
                 const ShadowFilterSettings& filter, const LocalShadowView& view);
    void MakeData(const LocalShadowsInputs& inputs, const LocalShadowSettings& settings,
                  const ShadowFilterSettings& filter);

    const RendererContext& m_context;
    InstanceCulling& m_instanceCulling;
    ClusterCulling& m_clusterCulling;
    ShadowDepthPass& m_depthPass;
    ShadowAtlas m_atlas;
    LocalShadowPlanner m_planner;
    LocalShadowCache m_cache;
    // Filled by Create.
    std::unique_ptr<ShadowCeilingPass> m_ceilingPass;
    std::unique_ptr<DynamicBuffer> m_lightBuffer;
    std::unique_ptr<DynamicBuffer> m_faceBuffer;
    nvrhi::TextureHandle m_noAtlas; // 1x1, for the frames without shadows.

    // Until the graph is executed.
    std::vector<LocalShadowData> m_lights;
    std::vector<LocalShadowFaceData> m_faces;
    std::vector<std::uint32_t> m_shadowOfLight;

    std::vector<LocalShadowMover> m_movers; // Kept for its memory.
    std::int32_t m_forcedLod = -1; // Of what is in the maps.
    bool m_hasCeilings = false; // Only PCSS reads them.
    Stats m_stats;
};

} // namespace reality::renderer
