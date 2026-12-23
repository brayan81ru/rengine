#include "Shadows/CascadeCache.h"

#include "Shadows/StaticCasterChanges.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace reality::renderer
{
namespace
{

// What a cascade draws, in the axes of the light. Whatever is outside of it is not in its map.
class MapVolume
{
public:
    MapVolume(const LightBasis& basis, const CascadeShape& shape, const CascadePlacement& placement,
              float casterDistance) noexcept
        : m_center(CascadeLayout::GetCenter(basis, shape, placement))
        , m_halfExtent(shape.halfExtent)
        , m_towardsLight(shape.halfExtent + static_cast<double>(casterDistance))
        , m_texelSize(shape.texelSize)
    {
    }

    // A box, by its center and its half size.
    bool Intersects(const glm::dvec3& center, const glm::dvec3& extents) const noexcept
    {
        const glm::dvec3 offset = center - m_center;
        return std::abs(offset.x) <= m_halfExtent + extents.x && std::abs(offset.y) <= m_halfExtent + extents.y
            && offset.z >= -m_halfExtent - extents.z && offset.z <= m_towardsLight + extents.z;
    }

    // The texels that something in the box may draw. minimum and maximum: of the box, in the plane of the map.
    TexelRect GetTexels(const glm::dvec2& minimum, const glm::dvec2& maximum) const noexcept
    {
        // As ShadowCascadeData: +Y of the light goes to the first row.
        const auto limit = [&](double value) {
            return static_cast<std::uint32_t>(std::clamp(value, 0.0, std::round(2.0 * m_halfExtent / m_texelSize)));
        };
        constexpr double kMargin = 1.0; // For the rounding of the vertices.
        return {limit(std::floor((minimum.x - m_center.x + m_halfExtent) / m_texelSize - kMargin)),
                limit(std::floor((m_center.y - maximum.y + m_halfExtent) / m_texelSize - kMargin)),
                limit(std::ceil((maximum.x - m_center.x + m_halfExtent) / m_texelSize + kMargin)),
                limit(std::ceil((m_center.y - minimum.y + m_halfExtent) / m_texelSize + kMargin))};
    }

private:
    glm::dvec3 m_center;
    double m_halfExtent;
    double m_towardsLight;
    double m_texelSize;
};

bool HasChanged(const MapVolume& volume, const LightBasis& basis, const StaticCasterChanges& changes) noexcept
{
    return std::ranges::any_of(changes.spheres, [&](const StaticCasterChanges::Sphere& sphere) {
        return volume.Intersects(basis.Transform(sphere.center), glm::dvec3(sphere.radius));
    });
}

// Around all that moves in the map, or nothing if it is empty. camera: in the axes of the light.
std::optional<TexelRect> FindMovable(const MapVolume& volume, const LightBasis& basis, const glm::dvec3& camera,
                                     std::span<const core::Aabb> bounds) noexcept
{
    const glm::dvec3 right = glm::abs(basis.right);
    const glm::dvec3 up = glm::abs(basis.up);
    const glm::dvec3 toLight = glm::abs(basis.toLight);
    glm::dvec2 minimum(std::numeric_limits<double>::infinity());
    glm::dvec2 maximum(-std::numeric_limits<double>::infinity());
    for (const core::Aabb& box : bounds)
    {
        const glm::dvec3 halfSize(box.GetExtents());
        const glm::dvec3 center = camera + basis.Transform(glm::dvec3(box.GetCenter()));
        const glm::dvec3 extents(glm::dot(right, halfSize), glm::dot(up, halfSize), glm::dot(toLight, halfSize));
        if (volume.Intersects(center, extents))
        {
            minimum = glm::min(minimum, glm::dvec2(center) - glm::dvec2(extents));
            maximum = glm::max(maximum, glm::dvec2(center) + glm::dvec2(extents));
        }
    }
    return minimum.x <= maximum.x ? std::optional(volume.GetTexels(minimum, maximum)) : std::nullopt;
}

} // namespace

std::span<const CascadeWork> CascadeCache::Update(const CascadeSettings& settings, const LightBasis& basis,
                                                  const CascadeLayout::Shapes& shapes, const glm::dvec3& camera,
                                                  const StaticCasterChanges& changes,
                                                  std::span<const core::Aabb> movableBounds)
{
    const bool isOutdated = !m_isValid || changes.isEverything || settings != m_settings || basis != m_basis
        || shapes != m_shapes;
    if (basis != m_basis)
    {
        // The texels turn around the camera, where they are seen, and not around where the previous light had them fixed.
        for (std::uint32_t i = 0; i < settings.count; ++i)
        {
            m_work[i].placement.anchor = CascadeLayout::GetWorldCenter(m_basis, m_shapes[i], m_work[i].placement);
        }
    }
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
            || HasChanged(MapVolume(basis, shapes[i], cascade.placement, settings.casterDistance), basis, changes);
        if (cascade.isDrawingStatic)
        {
            cascade.placement = CascadeLayout::Place(basis, shapes[i], camera, work[i].placement.anchor);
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
            const CascadePlacement next = CascadeLayout::Place(basis, shapes[i], camera, work[i].placement.anchor);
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
        if (work[i].isDrawingStatic)
        {
            m_composed[i] = {0, 0, settings.resolution, settings.resolution};
        }
        const std::optional<TexelRect> movable = FindMovable(
            MapVolume(basis, shapes[i], work[i].placement, settings.casterDistance), basis, lightCamera, movableBounds);
        work[i].isDrawingMovable = movable.has_value();
        work[i].restored = {};
        work[i].drawn = {};
        if (movable)
        {
            work[i].restored = m_composed[i];
            work[i].drawn = *movable;
            m_composed[i] = *movable;
        }
    }
    return work;
}

} // namespace reality::renderer
