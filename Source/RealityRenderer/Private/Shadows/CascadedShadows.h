#pragma once

#include "ShaderTypes/ShadowConstants.h"
#include "Shadows/CascadeCache.h"
#include "Shadows/ShadowMaps.h"
#include "Shadows/ShadowView.h"

#include <RealityCore/Math/Aabb.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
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
struct CascadeSettings;
struct CascadedShadowsInputs;
struct RendererContext;
struct ShadowFilterSettings;

// The shadow maps of the Sun: draws the cascades that CascadeCache says and leaves them ready to be read. For each one, in
// order, so that the lists of the culling of one can take the memory of the previous one:
//
//   static, if it is outdated:   culling of kFlagStaticCaster  -> clear the static slice   -> draw
//   what moves, if there is any: culling of kFlagMovableCaster -> restore the other slice   -> draw over it
//
// And, for PCSS, the ceilings of what has changed in all of them: see ShadowCeilingPass.
//
// The views are CullingView::ForShadowMap: the detail comes from the texel of the cascade and not from the camera, so a
// cached map is right wherever the camera is, and the shadow does not change with the level of detail of the object.
//
// Ownership: SceneRenderer. Lifetime: everything given to Create must outlive it. Threads: the Render Thread.
class CascadedShadows
{
public:
    struct Stats
    {
        std::uint32_t staticCascades = 0; // Drawn in the last frame.
        std::uint32_t movableCascades = 0;

        bool operator==(const Stats&) const = default;
    };

    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<CascadedShadows> Create(const RendererContext& context, InstanceCulling& instanceCulling,
                                                   ClusterCulling& clusterCulling, ShadowDepthPass& depthPass);

    ~CascadedShadows();

    CascadedShadows(const CascadedShadows&) = delete;
    CascadedShadows& operator=(const CascadedShadows&) = delete;

    // The light with cascades: the brightest of those that cast shadows and have illuminance, and the first one if they
    // are equal. Only one: the other directional lights cast no shadow. A pure function.
    static std::optional<std::size_t> FindLight(std::span<const DirectionalLightProxy> lights) noexcept;

    // Once for each graph, after GpuScene::AddUploadPass and ShadowDepthPass::Update, and before whoever reads the view.
    // It reads the CVars. Always a valid view, whose constants have the filter and the bias of the other lights too.
    ShadowView AddPasses(rendercore::RenderGraph& graph, const CascadedShadowsInputs& inputs);

    // See CascadeCache. Also for each frame with a camera in which AddPasses is not called.
    void Invalidate() noexcept { m_cache.Invalidate(); }
    void Reset() noexcept { m_cache.Reset(); } // Another scene.

    const Stats& GetStats() const noexcept { return m_stats; }

private:
    CascadedShadows(const RendererContext& context, InstanceCulling& instanceCulling, ClusterCulling& clusterCulling,
                    ShadowDepthPass& depthPass) noexcept;

    // Draws what the cache says, and fills m_constants.
    void AddCascades(rendercore::RenderGraph& graph, const CascadedShadowsInputs& inputs, const CascadeSettings& settings,
                     const ShadowFilterSettings& filter, const ShadowView& view);

    const RendererContext& m_context;
    InstanceCulling& m_instanceCulling;
    ClusterCulling& m_clusterCulling;
    ShadowDepthPass& m_depthPass;
    ShadowMaps m_maps;
    std::unique_ptr<ShadowCeilingPass> m_ceilingPass; // Filled by Create.
    CascadeCache m_cache;
    nvrhi::TextureHandle m_noMaps; // 1x1, for the frames without shadows.
    nvrhi::BufferHandle m_constantsBuffer; // Volatile, ShadowConstants.
    ShadowConstants m_constants; // Until the graph is executed.
    std::int32_t m_forcedLod = -1; // Of what is in the maps.
    bool m_hasCeilings = false; // Only PCSS reads them.
    std::vector<core::Aabb> m_movableBounds; // Kept for its memory.
    Stats m_stats;
};

} // namespace reality::renderer
