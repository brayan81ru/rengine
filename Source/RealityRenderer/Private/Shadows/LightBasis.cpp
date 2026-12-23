#include "Shadows/LightBasis.h"

#include <cmath>

namespace reality::renderer
{

LightBasis LightBasis::FromDirection(const glm::vec3& direction) noexcept
{
    const glm::dvec3 toLight = -glm::dvec3(direction);
    const double length = glm::length(toLight);
    if (!(length > 0.0) || !std::isfinite(length))
    {
        return {};
    }
    // The axes of the source are (u, v, w) = (x, -z, y), so that its pole is the zenith.
    const double u = toLight.x / length;
    const double v = -toLight.z / length;
    const double w = toLight.y / length;
    const double horizontal = u * u + v * v;
    if (horizontal == 0.0)
    {
        return w > 0.0 ? LightBasis{} : LightBasis{{1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, -1.0, 0.0}};
    }
    // 1 / (1 + w), without the cancellation of the lower hemisphere.
    const double a = w > 0.0 ? 1.0 / (1.0 + w) : (1.0 - w) / horizontal;
    const double b = -u * v * a;
    return {{1.0 - u * u * a, -u, -b}, {b, -v, v * v * a - 1.0}, {u, w, -v}};
}

} // namespace reality::renderer
