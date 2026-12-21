#include <RealityCore/Math/Frustum.h>

#include <limits>

namespace reality::core
{

namespace
{

// A normal this small, relative to the one of clip w, is rounding noise of an infinite far plane.
constexpr float kDegenerateNormalRatio = 4.0f * std::numeric_limits<float>::epsilon();

glm::vec4 NormalizePlane(const glm::vec4& plane, float clipWNormalLength) noexcept
{
    const float length = glm::length(glm::vec3(plane));
    if (length <= kDegenerateNormalRatio * clipWNormalLength)
    {
        return glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    }
    return plane / length;
}

} // namespace

Frustum::Frustum(const glm::mat4& viewProjection) noexcept
{
    // GLM matrices are column major, so the rows are the columns of the transpose.
    const glm::mat4 rows = glm::transpose(viewProjection);
    const glm::vec4& x = rows[0];
    const glm::vec4& y = rows[1];
    const glm::vec4& z = rows[2];
    const glm::vec4& w = rows[3];

    // Clip volume: -w <= x <= w, -w <= y <= w, 0 <= z <= w.
    const std::array<glm::vec4, kPlaneCount> planes{w + x, w - x, w + y, w - y, z, w - z};

    const float clipWNormalLength = glm::length(glm::vec3(w));
    for (std::size_t i = 0; i < kPlaneCount; ++i)
    {
        m_planes[i] = NormalizePlane(planes[i], clipWNormalLength);
    }
}

bool Frustum::Intersects(const Aabb& box) const noexcept
{
    if (box.IsEmpty())
    {
        return false;
    }

    const glm::vec3& min = box.GetMin();
    const glm::vec3& max = box.GetMax();
    for (const glm::vec4& plane : m_planes)
    {
        // The corner furthest along the normal: if it is outside, the whole box is.
        const glm::vec3 corner(plane.x >= 0.0f ? max.x : min.x,
                               plane.y >= 0.0f ? max.y : min.y,
                               plane.z >= 0.0f ? max.z : min.z);
        if (glm::dot(glm::vec3(plane), corner) + plane.w < 0.0f)
        {
            return false;
        }
    }
    return true;
}

bool Frustum::IntersectsSphere(const glm::vec3& center, float radius) const noexcept
{
    for (const glm::vec4& plane : m_planes)
    {
        if (glm::dot(glm::vec3(plane), center) + plane.w < -radius)
        {
            return false;
        }
    }
    return true;
}

} // namespace reality::core
