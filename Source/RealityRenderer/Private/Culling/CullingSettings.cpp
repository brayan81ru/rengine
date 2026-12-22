#include "Culling/CullingSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

constexpr float kMinErrorPixels = 0.1f;
constexpr float kMaxErrorPixels = 100.0f;

core::CVar<bool> CVarFrustumCulling("r.Culling.Frustum", true, "Does not draw what is outside of the view.");
core::CVar<std::int32_t> CVarMeshLod("r.Mesh.Lod", -1,
                                     "Level of detail of every mesh, 0 is the most detailed, limited to those it has. "
                                     "Negative: the one that r.Mesh.MaxErrorPixels gives.");
core::CVar<float> CVarMaxErrorPixels("r.Mesh.MaxErrorPixels", 1.0f,
                                     "Error on the screen, in pixels, that a mesh may have because of its level of "
                                     "detail, from 0.1 to 100. Smaller is more detailed.");

} // namespace

CullingSettings CullingSettings::FromCVars()
{
    CullingSettings settings;
    settings.isFrustumCulling = CVarFrustumCulling.Get();
    // The compute shaders are of the Ticket 7.2, and the HZB of the 7.3. Their CVars come with them.
    settings.isOcclusionCulling = false;
    settings.isOnCpu = true;
    settings.forcedLod = std::max(CVarMeshLod.Get(), -1);
    // In this order, NaN is the minimum.
    settings.maxErrorPixels = std::min(std::max(kMinErrorPixels, CVarMaxErrorPixels.Get()), kMaxErrorPixels);
    return settings;
}

} // namespace reality::renderer
