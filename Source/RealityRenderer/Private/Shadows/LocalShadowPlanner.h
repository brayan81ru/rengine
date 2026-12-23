#pragma once

#include "Shadows/LocalShadowRequest.h"

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace reality::renderer
{

struct LocalShadowSettings;
struct PunctualLightDistance;
struct PunctualLightProxy;
struct RelativeCamera;
struct ShadowFilterSettings;

// Which point and spot lights have a shadow in a frame, and with how many texels. Only the CPU.
//
// The lights whose volume, a sphere or a cone, touches the frustum go first, also those that are behind the camera and light
// something in front of it: they share the texels and MaxLights among them. The others are asked for after them, for
// LocalShadowCache to keep or prepare their maps only if there is room, so that they are ready when the camera turns.
//
// The importance of a light is the radius of its range on the screen, in pixels, as if the camera looked at it:
// range * focalPixels / max(distance, range / 10). It does not depend on where the camera looks. Neither does it depend on the
// brightness, which changes with a lamp that flickers and with the exposure.
//
// - Texels: resolutionScale * tanHalfAngle * importance / 2 for half of what a face sees, up to the next power of two
//   that has them. A side is kept until what it should be is out of it by the hysteresis.
// - Too few texels in the atlas: the side of the least important light in the view that can still be halved is halved, until
//   all of them fit in 7/8 of the atlas: the rest is for the maps that are being replaced. It grows again only if everything
//   fits in 3/4.
// - Turning: while the camera only turns, a light that stays in the view keeps its side, and the one that enters, which was not
//   seen, takes what is left up to 3/4, so that the next ones have room too. Only if not even the smallest one fits in 7/8 are the
//   others halved, and that is mixed as any other change of side. So nothing changes in sight.
// - Too many lights in the view: with more than maxLights, or than those that fit with the smallest side, the cutoff is the
//   importance of the first one that is left out, and the shadow is multiplied by smoothstep(cutoff, 1.3 * cutoff, importance).
//   That goes to its value in blendFrames frames, because the cutoff may jump when the camera turns; a light that enters starts
//   from it. The same with minPixels, from it to its double, and with PunctualLightDistance, both without time.
//   Lights are never turned off: without its shadow, light goes through walls, so maxLights should be enough for the scene.
// - A change of side is not seen: LocalShadowCache mixes both maps for some frames.
//
// Sources of the resolution from the size on the screen: Olsson et al., "Efficient Virtual Shadow Maps for Many Lights", I3D
// 2014; Sousa and Geffroy, "The Devil is in the Details: idTech 666", SIGGRAPH 2016.
//
// Ownership: LocalShadows. Threads: the Render Thread.
class LocalShadowPlanner
{
public:
    // Once per frame. lights: of the scene. Those without shadow or range, or that are too far, are left out, and one that is
    // off counts as out of the view. Two with the same objectId are a programming error (asserted; otherwise only the first one
    // counts). focalPixels: pixels of the image for each tangent, half of its height by projection[1][1]. settings: with the size
    // that the atlas has.
    //
    // First those in the view and then the others, from the most important light to the least; equal ones, by objectId. At most
    // kMaxLights that are not in the view. Valid until the next call.
    std::span<const LocalShadowRequest> Update(std::span<const PunctualLightProxy> lights, const RelativeCamera& camera,
                                               float focalPixels, const LocalShadowSettings& settings,
                                               const ShadowFilterSettings& filter, const PunctualLightDistance& distance);

    // Forgets the sides.
    void Reset() noexcept { m_states.clear(); }

private:
    // Of a light, from frame to frame.
    struct State
    {
        std::uint32_t wanted = 0; // Side by its size on the screen, with the hysteresis. 0: new.
        std::uint32_t used = 0; // At most wanted: the one that fits.
        float rank = 1.0f; // The part of the strength that comes from the cutoff.
        bool isVisible = false;
        bool wasSeen = false; // In the view, in some frame.
        std::uint64_t frame = 0; // The last Update that saw it.
    };

    struct Candidate
    {
        State* state = nullptr;
        std::uint64_t objectId = 0;
        std::uint32_t light = 0;
        std::uint32_t faceCount = 0;
        float importance = 0.0f;
        float strength = 0.0f; // Without the rank.
        std::uint32_t side = 0;
        bool isVisible = false;
        bool isKept = false; // Its side does not change in this frame.
        bool isReturning = false; // It was in the view before the camera turned away from it.
    };

    std::unordered_map<std::uint64_t, State> m_states; // By objectId.
    std::vector<Candidate> m_candidates; // Kept for their memory.
    std::vector<std::uint32_t> m_largerSides;
    std::vector<LocalShadowRequest> m_requests;
    glm::dvec3 m_camera{0.0}; // Of the last Update.
    float m_focalPixels = 0.0f;
    std::uint64_t m_frame = 0;
};

} // namespace reality::renderer
