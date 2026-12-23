#pragma once

#include "Shadows/LocalShadowEntry.h"
#include "Shadows/LocalShadowMover.h"
#include "Shadows/LocalShadowRequest.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/LocalShadowWork.h"
#include "Shadows/ShadowAtlasAllocator.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace reality::renderer
{

struct PunctualLightProxy;
struct StaticCasterChanges;

// Which tiles of ShadowAtlas each light has, and which faces are drawn in each frame. Only the CPU: LocalShadows does what it
// says.
//
// A face is drawn when:
// - Static: its map is new, or something static has changed in it (StaticCasterChanges). A light that stays still, in a
//   scene that does not change, is never drawn again.
// - Movable: something that can move is in it and has moved, or other ones are in it than in the last time. When the last one
//   leaves, the static slice is read again, and nothing is drawn.
// - Direct: the light has moved, turned or changed its cone or its range. The cache sees it by comparing the shapes, so a
//   light that is Movable and stays still for kStillFrames is as cheap as a Static one. PunctualLightProxy::isMovable only
//   says how it starts: Direct for the first kStillFrames, so that a lamp that has just appeared does not fill both slices.
// A change of color, intensity or radius of the source draws nothing, unless the radius moves the near plane.
//
// The order, up to facesPerFrame:
//   1. lights in the view without a ready map, or that enter it with one that is late; 2. in the view, Direct and Movable;
//   3. in the view, Static that has changed; 4. in the view, with another resolution; 5. the lights that are not in the view,
//   up to aheadFacesPerFrame, whose movable objects wait until they enter it.
// Within each group, by importance and whole maps: the faces of a map are drawn in the same frame, because the light may have
// moved between two of them. Those that have waited for kPatientFrames go first, and groups 3 and 4 then count as 2. The first
// map of a frame is always drawn. For what is left out: 1 gives no light yet, and then its light comes in blendFrames; 2 and 3
// keep the last map, which is late; 4 and 5 wait, and nothing is seen.
//
// A light keeps its tiles while the planner asks for it. If one in the view needs room, those of the lights that are not in it
// are taken, from the least important one. If there is still none, half of the side is asked for, and then half again; it is
// tried again in the next frames. If not even the smallest fits, the light stays as it was. In the view, a map with another
// side is mixed with the old one for blendFrames; out of it, it replaces it at once.
//
// Without r.Shadows.Cache.Enabled every face of the lights in the view is drawn in every frame, up to the same limit: the
// image is the same.
//
// Ownership: LocalShadows. Threads: the Render Thread.
class LocalShadowCache
{
public:
    static constexpr std::uint32_t kStillFrames = 8;
    static constexpr std::uint32_t kPatientFrames = 8;

    // What is kept was drawn with other materials or details: everything is drawn again, in the order and with the limit of
    // above. Until then the old maps are read, which are nearly right: without them, the lights would go off.
    void Invalidate() noexcept { m_isValid = false; }

    // The atlas has other textures, or none: everything is forgotten.
    void Reset() noexcept;

    struct Inputs
    {
        std::span<const PunctualLightProxy> lights; // Of the scene.
        std::span<const LocalShadowRequest> requests; // Of LocalShadowPlanner.
        // With the size and the pages of the atlas. If something changes that decides the place or the borders of the tiles,
        // everything is forgotten.
        const LocalShadowSettings& settings;
        const ShadowFilterSettings& filter;
        const StaticCasterChanges& staticChanges;
        std::span<const LocalShadowMover> movers;
        glm::dvec3 camera{0.0}; // World space.
    };

    // Once per frame. The maps of GetWork count as drawn.
    void Update(const Inputs& inputs);

    // Of the last Update, valid until the next one. The entries go in the order of the requests.
    std::span<const LocalShadowEntry> GetEntries() const noexcept { return m_entries; }
    std::span<const LocalShadowWork> GetWork() const noexcept { return m_work; } // Static ones first.

    // Lights in the view that needed something and were left for another frame.
    std::uint32_t GetWaitingCount() const noexcept { return m_waitingCount; }

    // Texels, for the statistics.
    std::uint64_t GetUsedTexels() const noexcept { return m_allocator.GetUsed(); }

private:
    static constexpr std::uint32_t kGrowthFrames = 30; // See Light::nextGrowth.
    static constexpr std::size_t kMapCount = 2; // The one of the light and the previous one.
    using Rects = std::array<TexelRect, LocalShadowShape::kMaxFaces>;

    // A map and what is in its composed slices.
    struct Slot
    {
        LocalShadowMap map;
        Rects composed; // Where they are not equal to the static ones.
        Rects wideComposed;
    };

    // What is kept of a light. The masks have a bit for each face.
    struct Light
    {
        std::array<Slot, kMapCount> slots;
        LocalShadowShape shape; // The one of this frame.
        std::uint32_t blendFramesLeft = 0;
        std::uint32_t stillFrames = 0;
        std::uint32_t waitedFrames = 0;
        std::uint32_t staleStatic = 0; // Something static has changed since it was drawn.
        std::uint32_t staleMovable = 0; // And something that moves.
        std::uint32_t movableFaces = 0; // With something that moves now.
        std::array<std::uint64_t, LocalShadowShape::kMaxFaces> movers{}; // Which ones.
        float readiness = 1.0f;
        std::uint64_t nextGrowth = 0; // The Update in which it asks again for a side for which there was no room.
        bool hasShape = false; // shape has the one of the last frame.
        bool isDirect = false; // Its maps have everything in the composed slices, and nothing in the static ones.
        bool isVisible = false;
        bool wasVisible = false;
        std::uint64_t lastFrame = 0; // The last Update that asked for it.

        bool HasMap() const noexcept { return slots[0].map.side != 0; }
        bool IsMoving() const noexcept { return stillFrames < kStillFrames; }
        bool HasOtherShape() const noexcept { return shape != slots[0].map.shape; }
        bool NeedsUpdate() const noexcept
        {
            return HasOtherShape() || (isDirect && !IsMoving()) || staleStatic != 0 || (isVisible && staleMovable != 0);
        }
    };

    // Something to draw for a light, whole or not at all.
    struct Job
    {
        std::uint32_t entry = 0;
        std::uint32_t group = 0;
        bool isImpatient = false;
        bool isResize = false;
    };

    void UpdateLight(Light& light, const PunctualLightProxy& proxy, const Inputs& inputs);
    void FindMovers(Light& light, const Inputs& inputs);
    void AddJobs(Light& light, std::uint32_t entry, const LocalShadowRequest& request);

    // Culled views, before doing it.
    std::uint32_t GetUpdateCost(const Light& light) const noexcept;
    static std::uint32_t GetFullCost(const Light& light, bool isBlending) noexcept;

    // Gives the light a new map, and leaves the old one as the previous one if isBlending. false: there is no room, and
    // nothing has changed.
    bool Allocate(Light& light, std::uint32_t entry, bool isBlending, const Inputs& inputs);
    bool TryAllocate(const LocalShadowShape& shape, std::uint32_t side, LocalShadowMap& map);
    void Free(const LocalShadowMap& map);

    // Add the work, and leave the light as after it.
    void DrawNew(Light& light, std::uint32_t entry, const Inputs& inputs);
    void DrawUpdate(Light& light, std::uint32_t entry, const Inputs& inputs);
    void DrawEverything(Light& light, std::size_t slot, std::uint32_t entry, const Inputs& inputs);
    void DrawMovable(Light& light, std::size_t slot, std::uint32_t face, std::uint32_t entry, const Inputs& inputs);

    std::unordered_map<std::uint64_t, Light> m_lights; // By PunctualLightProxy::objectId.
    ShadowAtlasAllocator m_allocator;
    LocalShadowSettings m_settings;
    ShadowFilterSettings m_filter;
    bool m_hasWideTiles = false;
    std::vector<Light*> m_requested; // By entry, during Update.
    std::vector<Job> m_jobs;
    std::vector<std::uint32_t> m_nearMovers;
    std::vector<LocalShadowEntry> m_entries;
    std::vector<LocalShadowWork> m_work;
    std::vector<LocalShadowWork> m_laterWork; // The one that is not Static.
    std::uint32_t m_waitingCount = 0;
    std::uint64_t m_frame = 0;
    bool m_isValid = false;
};

} // namespace reality::renderer
