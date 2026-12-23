#pragma once

#include "ShaderTypes/PunctualLightData.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reality::renderer
{

struct PunctualLightDistance;
struct RelativeCamera;
struct SceneProxy;

// The point and spot lights that can be seen in a frame, in the form of the GPU. Only the CPU: it needs no device.
//
// Ownership: SceneRenderer, which reuses it. Threads: the Render Thread.
class PunctualLightList
{
public:
    // 32 words for each cell of the grid. The acceptance of the Ticket 7.6 are 256.
    static constexpr std::uint32_t kMaxLights = 1024;

    // Replaces everything. camera: of the scene. Leaves out the lights without intensity or range, and those whose sphere
    // is out of the view. The order is the one of the scene. If there are more than kMaxLights, those that give the most
    // illuminance at the camera, or inside of their range, go first and the rest are left out, which is logged once.
    // Each light fades by its distance to the camera, see PunctualLightDistance, and beyond its limit it is left out.
    // shadowOfLight: LocalShadowView::shadowOfLight. Empty: none has a shadow.
    void Build(const SceneProxy& scene, const RelativeCamera& camera, const PunctualLightDistance& distance,
               std::span<const std::uint32_t> shadowOfLight);

    // Valid until the next Build.
    std::span<const PunctualLightData> GetLights() const noexcept { return m_lights; }

private:
    std::vector<PunctualLightData> m_lights;
    bool m_isLimitReported = false;
};

} // namespace reality::renderer
