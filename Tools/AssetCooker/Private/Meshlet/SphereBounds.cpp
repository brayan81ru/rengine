#include <Meshlet/SphereBounds.h>

#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace reality::cooker
{

float SphereBounds::RadiusAround(const float (&center)[3], std::span<const Sphere> spheres) noexcept
{
    double radius = 0.0;
    for (const Sphere& sphere : spheres)
    {
        double squared = 0.0;
        for (int axis = 0; axis < 3; ++axis)
        {
            const double difference = static_cast<double>(sphere.center[axis]) - static_cast<double>(center[axis]);
            squared += difference * difference;
        }
        // std::sqrt is correctly rounded on every platform.
        radius = std::max(radius, std::sqrt(squared) + static_cast<double>(sphere.radius));
    }
    float result = static_cast<float>(radius);
    if (static_cast<double>(result) < radius)
    {
        result = std::nextafter(result, std::numeric_limits<float>::infinity());
    }
    return result;
}

Sphere SphereBounds::Enclose(std::span<const Sphere> spheres)
{
    if (spheres.size() == 1)
    {
        return spheres.front();
    }
    const meshopt_Bounds bounds = meshopt_computeSphereBounds(spheres.front().center, spheres.size(), sizeof(Sphere),
                                                              &spheres.front().radius, sizeof(Sphere));
    Sphere result;
    std::copy_n(bounds.center, 3, result.center);
    result.radius = RadiusAround(result.center, spheres);
    return result;
}

} // namespace reality::cooker
