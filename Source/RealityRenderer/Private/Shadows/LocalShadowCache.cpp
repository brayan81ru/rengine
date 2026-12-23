#include "Shadows/LocalShadowCache.h"

#include "Shadows/LocalShadowLayout.h"
#include "Shadows/StaticCasterChanges.h"

#include <RealityRenderer/Scene/PunctualLightProxy.h>

#include <algorithm>
#include <bit>
#include <tuple>

namespace reality::renderer
{
namespace
{

constexpr std::uint32_t kGroupMissing = 1;
constexpr std::uint32_t kGroupMoving = 2;
constexpr std::uint32_t kGroupStatic = 3;
constexpr std::uint32_t kGroupResize = 4;
constexpr std::uint32_t kGroupHidden = 5;

std::uint32_t GetAllFaces(const LocalShadowShape& shape) noexcept
{
    return (1u << shape.faceCount) - 1;
}

// Another order gives the same sum. The finalizer of SplitMix64: Steele, Lea and Flood, "Fast Splittable Pseudorandom Number
// Generators", OOPSLA 2014.
std::uint64_t GetHash(std::uint32_t slot) noexcept
{
    std::uint64_t value = (std::uint64_t{slot} + 1) * 0x9E3779B97F4A7C15ull;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
    return value ^ (value >> 31);
}

// What decides the place, the size or the borders of the tiles.
bool HasSameTiles(const LocalShadowSettings& a, const LocalShadowSettings& b) noexcept
{
    return a.atlasSize == b.atlasSize && a.atlasPages == b.atlasPages && a.faceBlend == b.faceBlend;
}

float GetTileFocal(const LocalShadowShape& shape, std::uint32_t side, const LocalShadowSettings& settings,
                   const ShadowFilterSettings& filter) noexcept
{
    return LocalShadowLayout::GetFocal(shape, side, LocalShadowLayout::GetBorder(shape, side, settings, filter));
}

bool IsNear(const LocalShadowMover& mover, const glm::vec3& light, float range) noexcept
{
    const glm::vec3 nearest = glm::clamp(light, mover.bounds.GetMin(), mover.bounds.GetMax()) - light;
    return glm::dot(nearest, nearest) <= range * range;
}

LocalShadowWork MakeWork(std::uint32_t entry, std::uint32_t face, LocalShadowWork::Kind kind, bool isPrevious) noexcept
{
    LocalShadowWork work;
    work.entry = entry;
    work.face = face;
    work.kind = kind;
    work.isPrevious = isPrevious;
    return work;
}

} // namespace

void LocalShadowCache::Reset() noexcept
{
    m_lights.clear();
    m_isValid = false;
    m_settings.atlasPages = 0; // No settings have none: the allocator starts again in the next Update.
    m_entries.clear();
    m_work.clear();
    m_waitingCount = 0;
}

void LocalShadowCache::Update(const Inputs& inputs)
{
    ++m_frame;
    m_entries.clear();
    m_work.clear();
    m_laterWork.clear();
    m_jobs.clear();
    m_requested.clear();
    m_waitingCount = 0;

    const bool hasWideTiles = inputs.filter.filter == ShadowFilter::Pcss && inputs.filter.isUsingFarLayer;
    if (!HasSameTiles(inputs.settings, m_settings) || inputs.filter.GetReach() != m_filter.GetReach()
        || inputs.filter.maxRadius != m_filter.maxRadius || hasWideTiles != m_hasWideTiles)
    {
        m_lights.clear();
        m_allocator.Reset(inputs.settings.atlasSize, inputs.settings.atlasPages, LocalShadowSettings::kMinSide);
    }
    if (inputs.settings.maxErrorTexels != m_settings.maxErrorTexels || !inputs.settings.isCaching)
    {
        m_isValid = false;
    }
    m_settings = inputs.settings;
    m_filter = inputs.filter;
    m_hasWideTiles = hasWideTiles;

    for (const LocalShadowRequest& request : inputs.requests)
    {
        const PunctualLightProxy& proxy = inputs.lights[request.light];
        const auto [entry, isNew] = m_lights.try_emplace(proxy.objectId);
        Light& light = entry->second;
        if (isNew)
        {
            light.stillFrames = proxy.isMovable ? 0 : kStillFrames;
        }
        light.lastFrame = m_frame;
        light.wasVisible = light.isVisible;
        light.isVisible = request.isVisible;
        m_requested.push_back(&light); // The nodes of the map do not move.
    }
    // First, so that the others have their room.
    for (auto entry = m_lights.begin(); entry != m_lights.end();)
    {
        if (entry->second.lastFrame == m_frame)
        {
            ++entry;
            continue;
        }
        for (const Slot& slot : entry->second.slots)
        {
            Free(slot.map);
        }
        entry = m_lights.erase(entry);
    }

    for (std::uint32_t i = 0; i < m_requested.size(); ++i)
    {
        UpdateLight(*m_requested[i], inputs.lights[inputs.requests[i].light], inputs);
        AddJobs(*m_requested[i], i, inputs.requests[i]);
    }
    m_isValid = true;

    // The entries of a group are already by importance.
    std::ranges::stable_sort(m_jobs, [](const Job& a, const Job& b) {
        return std::tuple(a.group, !a.isImpatient) < std::tuple(b.group, !b.isImpatient);
    });
    std::uint32_t used = 0;
    std::uint32_t usedAhead = 0;
    for (const Job& job : m_jobs)
    {
        Light& light = *m_requested[job.entry];
        const bool isNew = job.isResize || !light.HasMap();
        // Both maps are read while they are mixed: the old one has to be right too.
        const bool isBlending =
            light.HasMap() && light.isVisible && light.wasVisible && inputs.settings.blendFrames != 0;
        if (light.HasMap() && (job.isResize ? isBlending && light.NeedsUpdate() : !light.NeedsUpdate()))
        {
            continue; // Its update has been left for another frame, or is in the new map.
        }
        const std::uint32_t cost = isNew ? GetFullCost(light, isBlending) : GetUpdateCost(light);
        bool canDraw = used == 0 || used + cost <= inputs.settings.facesPerFrame;
        if (job.group == kGroupHidden)
        {
            const std::uint32_t limit = inputs.settings.aheadFacesPerFrame;
            canDraw = canDraw && limit != 0 && (usedAhead == 0 || usedAhead + cost <= limit);
        }
        if (canDraw && isNew)
        {
            if (!Allocate(light, job.entry, isBlending, inputs))
            {
                light.nextGrowth = m_frame + kGrowthFrames;
                // Without room, a light that has a map goes on with it, and one that is hidden has nothing to wait for.
                m_waitingCount += light.isVisible && !light.HasMap() ? 1 : 0;
                continue;
            }
            DrawNew(light, job.entry, inputs);
        }
        else if (canDraw)
        {
            DrawUpdate(light, job.entry, inputs);
        }
        else
        {
            light.waitedFrames += light.isVisible ? 1 : 0;
            m_waitingCount += light.isVisible ? 1 : 0;
            continue;
        }
        light.waitedFrames = 0;
        used += cost;
        usedAhead += job.group == kGroupHidden ? cost : 0;
    }
    m_work.insert(m_work.end(), m_laterWork.begin(), m_laterWork.end());

    const float step = 1.0f / static_cast<float>(std::max(inputs.settings.blendFrames, 1u));
    for (std::uint32_t i = 0; i < m_requested.size(); ++i)
    {
        Light& light = *m_requested[i];
        const bool isReady = light.HasMap();
        if (light.isVisible && !isReady)
        {
            light.readiness = 0.0f;
        }
        else
        {
            light.readiness = light.isVisible ? std::min(light.readiness + step, 1.0f) : 1.0f;
        }
        LocalShadowEntry& entry = m_entries.emplace_back();
        entry.light = inputs.requests[i].light;
        entry.strength = inputs.requests[i].strength;
        entry.map = light.slots[0].map;
        entry.readiness = light.readiness;
        if (light.blendFramesLeft != 0)
        {
            entry.previous = light.slots[1].map;
            entry.previousBlend = std::min(static_cast<float>(light.blendFramesLeft)
                                               / static_cast<float>(inputs.settings.blendFrames + 1),
                                           1.0f);
        }
    }
}

void LocalShadowCache::UpdateLight(Light& light, const PunctualLightProxy& proxy, const Inputs& inputs)
{
    if (light.blendFramesLeft != 0 && (--light.blendFramesLeft == 0 || !light.isVisible))
    {
        light.blendFramesLeft = 0;
        Free(light.slots[1].map);
        light.slots[1] = {};
    }
    const LocalShadowShape shape = LocalShadowLayout::MakeShape(proxy, inputs.settings);
    light.stillFrames = !light.hasShape || shape == light.shape ? std::min(light.stillFrames + 1, kStillFrames) : 0;
    light.hasShape = true;
    if (light.HasMap() && shape.faceCount != light.slots[0].map.shape.faceCount)
    {
        // Another kind of light: nothing of what it had is of use.
        for (Slot& slot : light.slots)
        {
            Free(slot.map);
            slot = {};
        }
        light.blendFramesLeft = 0;
    }
    light.shape = shape;
    const std::uint32_t all = GetAllFaces(shape);
    if (!light.HasMap())
    {
        light.staleStatic = 0;
        light.staleMovable = 0;
        FindMovers(light, inputs);
        return;
    }
    if (!m_isValid || inputs.staticChanges.isEverything)
    {
        light.staleStatic = all;
        light.staleMovable = all;
    }
    for (const StaticCasterChanges::Sphere& sphere : inputs.staticChanges.spheres)
    {
        const glm::dvec3 center = sphere.center - shape.position;
        const double reach = shape.range + sphere.radius;
        if (light.staleStatic == all || glm::dot(center, center) > reach * reach)
        {
            continue;
        }
        const core::Aabb bounds(glm::vec3(center - sphere.radius), glm::vec3(center + sphere.radius));
        const LocalShadowMap& map = light.slots[0].map;
        const float focal = GetTileFocal(map.shape, map.side, m_settings, m_filter);
        for (std::uint32_t face = 0; face < shape.faceCount; ++face)
        {
            const TexelRect rect =
                LocalShadowLayout::FindRect(shape, face, map.faces[face].tile, focal, bounds, shape.position);
            light.staleStatic |= rect.IsEmpty() ? 0u : 1u << face;
        }
    }
    FindMovers(light, inputs);
}

void LocalShadowCache::FindMovers(Light& light, const Inputs& inputs)
{
    const glm::vec3 position(light.shape.position - inputs.camera);
    m_nearMovers.clear();
    for (std::uint32_t i = 0; i < inputs.movers.size(); ++i)
    {
        if (IsNear(inputs.movers[i], position, light.shape.range))
        {
            m_nearMovers.push_back(i);
        }
    }

    // In a tile of any size, because only whether the face sees them counts. The smallest one has the widest border.
    const ShadowTile tile{0, 0, 0, LocalShadowSettings::kMinSide};
    const float focal = GetTileFocal(light.shape, tile.side, m_settings, m_filter);
    light.movableFaces = 0;
    for (std::uint32_t face = 0; face < light.shape.faceCount; ++face)
    {
        std::uint64_t movers = 0;
        bool hasMoved = false;
        for (const std::uint32_t index : m_nearMovers)
        {
            const LocalShadowMover& mover = inputs.movers[index];
            if (!LocalShadowLayout::FindRect(light.shape, face, tile, focal, mover.bounds, inputs.camera).IsEmpty())
            {
                movers += GetHash(mover.slot);
                hasMoved = hasMoved || mover.hasMoved;
                light.movableFaces |= 1u << face;
            }
        }
        if (hasMoved || movers != light.movers[face])
        {
            light.staleMovable |= 1u << face;
        }
        light.movers[face] = movers;
        if (!light.isDirect && (light.movableFaces & (1u << face)) == 0 && (light.staleStatic & (1u << face)) == 0)
        {
            // Nothing that moves is left in it: the static slice is right.
            for (Slot& slot : light.slots)
            {
                slot.map.faces[face].isComposed = false;
            }
            light.staleMovable &= ~(1u << face);
        }
    }
}

void LocalShadowCache::AddJobs(Light& light, std::uint32_t entry, const LocalShadowRequest& request)
{
    const bool isEntering = light.isVisible && !light.wasVisible;
    const bool isImpatient = light.waitedFrames >= kPatientFrames;
    if (!light.HasMap())
    {
        m_jobs.push_back({entry, light.isVisible ? kGroupMissing : kGroupHidden, isImpatient, false});
        return;
    }
    if (light.HasOtherShape())
    {
        light.staleStatic = GetAllFaces(light.shape);
        light.staleMovable = light.staleStatic;
    }
    const auto add = [&](std::uint32_t group, bool isResize) {
        if (!light.isVisible)
        {
            group = kGroupHidden;
        }
        else if (isEntering)
        {
            group = kGroupMissing;
        }
        else if (isImpatient)
        {
            group = kGroupMoving;
        }
        m_jobs.push_back({entry, group, isImpatient, isResize});
    };
    // Not while the last one is being replaced.
    const LocalShadowMap& map = light.slots[0].map;
    const bool isResizing = (request.side != map.side || request.neededSide != map.neededSide)
        && light.slots[1].map.side == 0 && m_frame >= light.nextGrowth;
    // Of a map that is replaced at once, nothing has to be updated.
    const bool isResizeFirst = isResizing && (!light.isVisible || isEntering);
    const bool isWaitingToStop = !light.isVisible && light.IsMoving();
    if (isResizeFirst && !isWaitingToStop)
    {
        add(kGroupResize, true);
    }
    if (light.NeedsUpdate() && !isWaitingToStop)
    {
        add(light.HasOtherShape() || light.staleMovable != 0 ? kGroupMoving : kGroupStatic, false);
    }
    if (isResizing && !isResizeFirst)
    {
        add(kGroupResize, true);
    }
}

std::uint32_t LocalShadowCache::GetFullCost(const Light& light, bool isBlending) noexcept
{
    const bool isDirect = isBlending ? light.isDirect : light.IsMoving();
    const std::uint32_t faces = light.shape.faceCount;
    return isDirect || !light.isVisible ? faces : faces + static_cast<std::uint32_t>(std::popcount(light.movableFaces));
}

std::uint32_t LocalShadowCache::GetUpdateCost(const Light& light) const noexcept
{
    const std::uint32_t mapCount = light.slots[1].map.side != 0 ? 2 : 1;
    if (light.HasOtherShape() || (light.isDirect && !light.IsMoving()))
    {
        return mapCount * GetFullCost(light, false);
    }
    if (light.isDirect)
    {
        return mapCount * static_cast<std::uint32_t>(std::popcount(light.staleStatic | light.staleMovable));
    }
    const std::uint32_t movable = light.isVisible ? (light.staleStatic | light.staleMovable) & light.movableFaces : 0;
    return mapCount * static_cast<std::uint32_t>(std::popcount(light.staleStatic) + std::popcount(movable));
}

bool LocalShadowCache::TryAllocate(const LocalShadowShape& shape, std::uint32_t side, LocalShadowMap& map)
{
    map = {};
    map.shape = shape;
    map.side = side;
    const bool hasWideTiles = m_hasWideTiles && side >= LocalShadowLayout::kMinSideWithWide;
    bool isComplete = true;
    for (std::uint32_t face = 0; face < shape.faceCount && isComplete; ++face)
    {
        map.faces[face].tile = m_allocator.Allocate(side);
        isComplete = !map.faces[face].tile.IsEmpty();
        if (isComplete && hasWideTiles)
        {
            map.faces[face].wideTile = m_allocator.Allocate(LocalShadowLayout::kWideSide);
            isComplete = !map.faces[face].wideTile.IsEmpty();
        }
    }
    if (!isComplete)
    {
        Free(map);
        map = {};
    }
    return isComplete;
}

void LocalShadowCache::Free(const LocalShadowMap& map)
{
    for (const LocalShadowMap::Face& face : map.faces)
    {
        m_allocator.Free(face.tile);
        m_allocator.Free(face.wideTile);
    }
}

bool LocalShadowCache::Allocate(Light& light, std::uint32_t entry, bool isBlending, const Inputs& inputs)
{
    std::uint32_t side = inputs.requests[entry].side;
    const std::uint32_t current = light.slots[0].map.side;
    LocalShadowMap map;
    bool isFound = TryAllocate(light.shape, side, map);
    if (!isFound && light.isVisible)
    {
        // Those that are not in the view go last, from the most important one.
        for (std::size_t i = m_requested.size(); i-- > 0 && !inputs.requests[i].isVisible && !isFound;)
        {
            Light& hidden = *m_requested[i];
            if (hidden.HasMap())
            {
                for (Slot& slot : hidden.slots)
                {
                    Free(slot.map);
                    slot = {};
                }
                hidden.blendFramesLeft = 0;
                isFound = TryAllocate(light.shape, side, map);
            }
        }
        while (!isFound && side / 2 > current && side > LocalShadowSettings::kMinSide)
        {
            side /= 2;
            isFound = TryAllocate(light.shape, side, map);
        }
    }
    if (!isFound)
    {
        return false;
    }
    if (isBlending)
    {
        // What has been drawn in this frame goes with it.
        for (std::vector<LocalShadowWork>* const list : {&m_work, &m_laterWork})
        {
            for (LocalShadowWork& work : *list)
            {
                work.isPrevious = work.isPrevious || work.entry == entry;
            }
        }
        light.slots[1] = light.slots[0];
        light.blendFramesLeft = inputs.settings.blendFrames;
    }
    else
    {
        Free(light.slots[0].map);
        light.isDirect = light.IsMoving();
    }
    light.slots[0] = {};
    light.slots[0].map = map;
    light.slots[0].map.neededSide = inputs.requests[entry].neededSide;
    return true;
}

void LocalShadowCache::DrawNew(Light& light, std::uint32_t entry, const Inputs& inputs)
{
    DrawEverything(light, 0, entry, inputs);
    light.staleStatic = 0;
    light.staleMovable = light.isVisible || light.isDirect ? 0 : light.movableFaces;
}

void LocalShadowCache::DrawEverything(Light& light, std::size_t slotIndex, std::uint32_t entry, const Inputs& inputs)
{
    Slot& slot = light.slots[slotIndex];
    slot.map.shape = light.shape;
    for (std::uint32_t face = 0; face < light.shape.faceCount; ++face)
    {
        LocalShadowMap::Face& tiles = slot.map.faces[face];
        const auto kind = light.isDirect ? LocalShadowWork::Kind::Direct : LocalShadowWork::Kind::Static;
        (light.isDirect ? m_laterWork : m_work).push_back(MakeWork(entry, face, kind, slotIndex != 0));
        tiles.isComposed = light.isDirect;
        slot.composed[face] = tiles.tile.GetRect();
        slot.wideComposed[face] = tiles.wideTile.GetRect();
        if (!light.isDirect && light.isVisible && (light.movableFaces & (1u << face)) != 0)
        {
            DrawMovable(light, slotIndex, face, entry, inputs);
        }
    }
}

void LocalShadowCache::DrawMovable(Light& light, std::size_t slotIndex, std::uint32_t face, std::uint32_t entry,
                                   const Inputs& inputs)
{
    Slot& slot = light.slots[slotIndex];
    LocalShadowMap::Face& tiles = slot.map.faces[face];
    LocalShadowWork work = MakeWork(entry, face, LocalShadowWork::Kind::Movable, slotIndex != 0);
    work.restored = slot.composed[face];
    work.wideRestored = slot.wideComposed[face];
    const float focal = GetTileFocal(light.shape, tiles.tile.side, m_settings, m_filter);
    const float wideFocal =
        tiles.wideTile.IsEmpty() ? 1.0f : GetTileFocal(light.shape, tiles.wideTile.side, m_settings, m_filter);
    const glm::vec3 position(light.shape.position - inputs.camera);
    for (const LocalShadowMover& mover : inputs.movers)
    {
        if (!IsNear(mover, position, light.shape.range))
        {
            continue;
        }
        work.drawn = work.drawn.GetUnion(
            LocalShadowLayout::FindRect(light.shape, face, tiles.tile, focal, mover.bounds, inputs.camera));
        if (!tiles.wideTile.IsEmpty())
        {
            work.wideDrawn = work.wideDrawn.GetUnion(
                LocalShadowLayout::FindRect(light.shape, face, tiles.wideTile, wideFocal, mover.bounds, inputs.camera));
        }
    }
    slot.composed[face] = work.drawn;
    slot.wideComposed[face] = work.wideDrawn;
    tiles.isComposed = true;
    m_laterWork.push_back(work);
}

void LocalShadowCache::DrawUpdate(Light& light, std::uint32_t entry, const Inputs& inputs)
{
    const bool isWhole = light.HasOtherShape() || (light.isDirect && !light.IsMoving());
    if (isWhole)
    {
        light.isDirect = light.IsMoving();
    }
    for (std::size_t i = 0; i < kMapCount; ++i)
    {
        Slot& slot = light.slots[i];
        if (slot.map.side == 0)
        {
            continue;
        }
        if (isWhole)
        {
            DrawEverything(light, i, entry, inputs);
            continue;
        }
        for (std::uint32_t face = 0; face < light.shape.faceCount; ++face)
        {
            const std::uint32_t bit = 1u << face;
            const bool isStale = ((light.staleStatic | light.staleMovable) & bit) != 0;
            LocalShadowMap::Face& tiles = slot.map.faces[face];
            if (light.isDirect && isStale)
            {
                m_laterWork.push_back(MakeWork(entry, face, LocalShadowWork::Kind::Direct, i != 0));
                continue;
            }
            if (!isStale)
            {
                continue;
            }
            if ((light.staleStatic & bit) != 0)
            {
                m_work.push_back(MakeWork(entry, face, LocalShadowWork::Kind::Static, i != 0));
                slot.composed[face] = tiles.tile.GetRect();
                slot.wideComposed[face] = tiles.wideTile.GetRect();
            }
            if ((light.movableFaces & bit) == 0)
            {
                tiles.isComposed = false;
            }
            else if (light.isVisible)
            {
                DrawMovable(light, i, face, entry, inputs);
            }
        }
    }
    light.staleStatic = 0;
    light.staleMovable = light.isVisible || light.isDirect ? 0 : light.movableFaces;
}

} // namespace reality::renderer
