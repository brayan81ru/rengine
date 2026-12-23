#include "Shadows/CascadeCache.h"

#include "Shadows/StaticCasterChanges.h"

#include <algorithm>
#include <cmath>

namespace reality::renderer
{
namespace
{

// What a cascade draws, in the axes of the light. Whatever is outside of it is not in its map.
class MapVolume
{
public:
    MapVolume(const CascadeShape& shape, const CascadePlacement& placement, float casterDistance) noexcept
        : m_center(CascadeLayout::GetCenter(shape, placement))
        , m_halfExtent(shape.halfExtent)
        , m_towardsLight(shape.halfExtent + static_cast<double>(casterDistance))
    {
    }

    // A box, by its center and its half size.
    bool Intersects(const glm::dvec3& center, const glm::dvec3& extents) const noexcept
    {
        const glm::dvec3 offset = center - m_center;
        return std::abs(offset.x) <= m_halfExtent + extents.x && std::abs(offset.y) <= m_halfExtent + extents.y
            && offset.z >= -m_halfExtent - extents.z && offset.z <= m_towardsLight + extents.z;
    }

private:
    glm::dvec3 m_center;
    double m_halfExtent;
    double m_towardsLight;
};

bool HasChanged(const MapVolume& volume, const LightBasis& basis, const StaticCasterChanges& changes) noexcept
{
    return std::ranges::any_of(changes.spheres, [&](const StaticCasterChanges::Sphere& sphere) {
        return volume.Intersects(basis.Transform(sphere.center), glm::dvec3(sphere.radius));
    });
}

// camera: in the axes of the light.
bool HasMovable(const MapVolume& volume, const LightBasis& basis, const glm::dvec3& camera,
                std::span<const core::Aabb> bounds) noexcept
{
    const glm::dvec3 right = glm::abs(basis.right);
    const glm::dvec3 up = glm::abs(basis.up);
    const glm::dvec3 toLight = glm::abs(basis.toLight);
    return std::ranges::any_of(bounds, [&](const core::Aabb& box) {
        const glm::dvec3 extents(box.GetExtents());
        return volume.Intersects(camera + basis.Transform(glm::dvec3(box.GetCenter())),
                                 {glm::dot(right, extents), glm::dot(up, extents), glm::dot(toLight, extents)});
    });
}

} // namespace

std::span<const CascadeWork> CascadeCache::Update(const CascadeSettings& settings, const LightBasis& basis,
                                                  const CascadeLayout::Shapes& shapes, const glm::dvec3& camera,
                                                  const StaticCasterChanges& changes,
                                                  std::span<const core::Aabb> movableBounds)
{
    const bool isOutdated = !m_isValid || changes.isEverything || settings != m_settings || basis != m_basis
        || shapes != m_shapes;
    m_settings = settings;
    m_basis = basis;
    m_shapes = shapes;
    m_isValid = true;

    const std::span<CascadeWork> work = std::span(m_work).first(settings.count);
    std::uint32_t drawnCount = 0;
    for (std::uint32_t i = 0; i < settings.count; ++i)
    {
        CascadeWork& cascade = work[i];
        cascade.isDrawingStatic = isOutdated || CascadeLayout::GetGuardUse(basis, shapes[i], cascade.placement, camera) > 1.0
            || HasChanged(MapVolume(shapes[i], cascade.placement, settings.casterDistance), basis, changes);
        if (cascade.isDrawingStatic)
        {
            cascade.placement = CascadeLayout::Place(basis, shapes[i], camera);
            ++drawnCount;
        }
    }

    // In advance, if there is nothing that could not wait.
    for (; drawnCount < settings.updatesPerFrame; ++drawnCount)
    {
        CascadeWork* most = nullptr;
        CascadePlacement placement;
        double mostUse = static_cast<double>(settings.refreshFraction);
        for (std::uint32_t i = 0; i < settings.count; ++i)
        {
            const double use = CascadeLayout::GetGuardUse(basis, shapes[i], work[i].placement, camera);
            const CascadePlacement next = CascadeLayout::Place(basis, shapes[i], camera);
            if (!work[i].isDrawingStatic && use > mostUse && next != work[i].placement)
            {
                most = &work[i];
                placement = next;
                mostUse = use;
            }
        }
        if (most == nullptr)
        {
            break;
        }
        most->placement = placement;
        most->isDrawingStatic = true;
    }

    const glm::dvec3 lightCamera = basis.Transform(camera);
    for (std::uint32_t i = 0; i < settings.count; ++i)
    {
        work[i].isDrawingStatic |= !settings.isCaching;
        work[i].isDrawingMovable = HasMovable(MapVolume(shapes[i], work[i].placement, settings.casterDistance), basis,
                                              lightCamera, movableBounds);
    }
    return work;
}

} // namespace reality::renderer
