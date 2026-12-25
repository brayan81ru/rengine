#pragma once

#include "Shadows/CascadeLayout.h"
#include "Shadows/CascadePlacement.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/CascadeWork.h"
#include "Shadows/LightBasis.h"

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstdint>
#include <span>

namespace reality::renderer
{

struct StaticCasterChanges;

// Decides which cascades are drawn in each frame, and where they are. Only the CPU: CascadedShadows does what it says.
//
// The static map of a cascade is drawn again when:
// - the light, the settings or the shapes are not the same, or after Invalidate: all of them, at once;
// - the camera has left its guard, or something static has changed in it: that one, in this frame;
// - the camera has used more than refreshFraction of its guard: those that have used the most, up to updatesPerFrame
//   in the frame with those of the other reasons.
// When the light changes, the texels are fixed to the world again from the center that each cascade had: they turn around the
// camera, wherever it is in the world, so while the light moves the edges near it change as little as they can.
//
// Without r.Shadows.Cache.Enabled all of them are drawn in every frame, in the same places: the image is the same.
//
// All the static objects of the map are drawn again, and not only the border that is new, which is what Acton explains in
// "CSM Scrolling", SIGGRAPH 2012 (Insomniac Games, from which the idea of caching comes). With the guard an update is not
// frequent, and it needs no clipping by strips. If the measures ask for it, it fits here without changing the contract.
//
// The copies with what moves are kept too: only the rectangle where something was the last time is restored. One for each
// cascade, around everything that moves in it.
//
// Ownership: CascadedShadows. Threads: the Render Thread.
class CascadeCache
{
public:
    // The maps have no contents that can be used: the first time, when the textures are made again, when a frame that had to
    // draw them could not, or if a program of a material that was a fallback is ready (see MaterialPrograms).
    void Invalidate() noexcept { m_isValid = false; }

    // Another scene: also forgets where the texels were fixed, as if it had just been created.
    void Reset() noexcept { *this = CascadeCache(); }

    // Once per frame. camera: world space. movableBounds: of the objects that move and cast shadows, relative to the
    // camera. shapes: those of the settings.
    // The result, one for each cascade, is valid until the next call. The maps with isDrawingStatic count as drawn.
    std::span<const CascadeWork> Update(const CascadeSettings& settings, const LightBasis& basis,
                                        const CascadeLayout::Shapes& shapes, const glm::dvec3& camera,
                                        const StaticCasterChanges& changes, std::span<const core::Aabb> movableBounds);

private:
    CascadeSettings m_settings;
    LightBasis m_basis;
    CascadeLayout::Shapes m_shapes;
    std::array<CascadeWork, CascadeSettings::kMaxCount> m_work;
    std::array<TexelRect, CascadeSettings::kMaxCount> m_composed; // What moves was drawn there, see CascadeWork::restored.
    bool m_isValid = false;
};

} // namespace reality::renderer
