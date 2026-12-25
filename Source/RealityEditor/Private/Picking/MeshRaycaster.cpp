#include <RealityEditor/Picking/MeshRaycaster.h>

#include <RealityCore/Assets/MeshView.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace reality::editor
{
namespace
{

// In the space of the mesh. The direction is not normalized, so a distance along it is the same as in the world.
struct LocalRay
{
    glm::dvec3 origin;
    glm::dvec3 direction;
};

std::optional<LocalRay> ToLocal(const ViewportRay& ray, const core::WorldTransform& transform) noexcept
{
    const glm::dvec3& scale = transform.m_scale;
    if (scale.x == 0.0 || scale.y == 0.0 || scale.z == 0.0)
    {
        return std::nullopt;
    }
    const glm::dquat inverse = glm::conjugate(transform.m_rotation);
    return LocalRay{(inverse * (ray.m_origin - transform.m_position)) / scale, (inverse * ray.m_direction) / scale};
}

std::uint32_t ReadIndex(const core::MeshLodStreams& streams, std::size_t index) noexcept
{
    if (streams.m_indexStride == 2)
    {
        std::uint16_t value = 0;
        std::memcpy(&value, streams.m_indices.data() + index * 2, sizeof(value));
        return value;
    }
    std::uint32_t value = 0;
    std::memcpy(&value, streams.m_indices.data() + index * 4, sizeof(value));
    return value;
}

} // namespace

std::optional<double> MeshRaycaster::HitBounds(const ViewportRay& ray, const core::Aabb& bounds,
                                               const core::WorldTransform& transform) noexcept
{
    const std::optional<LocalRay> local = ToLocal(ray, transform);
    if (!local || bounds.IsEmpty())
    {
        return std::nullopt;
    }
    double enter = 0.0;
    double exit = std::numeric_limits<double>::max();
    for (glm::length_t axis = 0; axis < 3; ++axis)
    {
        const double minimum = static_cast<double>(bounds.GetMin()[axis]);
        const double maximum = static_cast<double>(bounds.GetMax()[axis]);
        if (local->direction[axis] == 0.0)
        {
            if (local->origin[axis] < minimum || local->origin[axis] > maximum)
            {
                return std::nullopt;
            }
            continue;
        }
        double near = (minimum - local->origin[axis]) / local->direction[axis];
        double far = (maximum - local->origin[axis]) / local->direction[axis];
        if (near > far)
        {
            std::swap(near, far);
        }
        enter = std::max(enter, near);
        exit = std::min(exit, far);
    }
    return enter <= exit ? std::optional<double>(enter) : std::nullopt;
}

std::optional<MeshHit> MeshRaycaster::HitTriangles(const ViewportRay& ray, const core::MeshView& mesh,
                                                   const core::WorldTransform& transform) noexcept
{
    const std::optional<LocalRay> local = ToLocal(ray, transform);
    if (!local || mesh.GetLods().empty())
    {
        return std::nullopt;
    }
    const core::MeshLodStreams& streams = mesh.GetStreams(0);
    const auto vertex = [&streams](std::size_t index) {
        const auto& position = streams.m_positions[ReadIndex(streams, index)];
        float values[3];
        static_assert(sizeof(position) >= sizeof(values));
        std::memcpy(values, &position, sizeof(values));
        return glm::dvec3(values[0], values[1], values[2]);
    };
    std::optional<double> nearest;
    std::size_t nearestIndex = 0; // The first one of its triangle.
    const std::size_t count = mesh.GetLods().front().m_indexCount;
    for (std::size_t i = 0; i + 2 < count; i += 3)
    {
        const glm::dvec3 a = vertex(i);
        const glm::dvec3 edge1 = vertex(i + 1) - a;
        const glm::dvec3 edge2 = vertex(i + 2) - a;
        const glm::dvec3 p = glm::cross(local->direction, edge2);
        const double determinant = glm::dot(edge1, p);
        // Both sides. Zero: parallel to the triangle, or a triangle without area.
        if (std::abs(determinant) <= std::numeric_limits<double>::min())
        {
            continue;
        }
        const double inverse = 1.0 / determinant;
        const glm::dvec3 toOrigin = local->origin - a;
        const double u = glm::dot(toOrigin, p) * inverse;
        if (u < 0.0 || u > 1.0)
        {
            continue;
        }
        const glm::dvec3 q = glm::cross(toOrigin, edge1);
        const double v = glm::dot(local->direction, q) * inverse;
        if (v < 0.0 || u + v > 1.0)
        {
            continue;
        }
        const double distance = glm::dot(edge2, q) * inverse;
        if (distance >= 0.0 && (!nearest || distance < *nearest))
        {
            nearest = distance;
            nearestIndex = i;
        }
    }
    if (!nearest)
    {
        return std::nullopt;
    }
    MeshHit hit{.m_distance = *nearest};
    for (const core::MeshSubmesh& submesh : mesh.GetSubmeshes(0))
    {
        if (nearestIndex >= submesh.m_firstIndex && nearestIndex - submesh.m_firstIndex < submesh.m_indexCount)
        {
            hit.m_materialSlot = submesh.m_materialSlot;
        }
    }
    return hit;
}

} // namespace reality::editor
