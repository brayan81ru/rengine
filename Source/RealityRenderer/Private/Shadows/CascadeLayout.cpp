#include "Shadows/CascadeLayout.h"

#include "ShaderTypes/ShadowCascadeData.h"
#include "Shadows/LightBasis.h"

#include <algorithm>
#include <cmath>

namespace reality::renderer
{
namespace
{

double GetStep(const CascadeShape& shape) noexcept
{
    return shape.texelSize * CascadeLayout::kSnapTexels;
}

// From the anchor, in the axes of the light.
glm::dvec3 GetOffset(const CascadeShape& shape, const CascadePlacement& placement) noexcept
{
    return glm::dvec3(static_cast<double>(placement.x), static_cast<double>(placement.y),
                      static_cast<double>(placement.z))
        * GetStep(shape);
}

} // namespace

CascadeLayout::Shapes CascadeLayout::MakeShapes(const CascadeSettings& settings, float maxFilterRadius) noexcept
{
    Shapes shapes;
    const double border = std::ceil(static_cast<double>(maxFilterRadius)) + kFilterMargin;
    const double usedTexels = settings.resolution - 2.0 * border;
    for (std::uint32_t i = 0; i < settings.count; ++i)
    {
        CascadeShape& shape = shapes[i];
        const double first = settings.firstDistance;
        const double last = settings.distance;
        shape.radius = i + 1 == settings.count
            ? last
            : first * std::pow(last / first, static_cast<double>(i) / (settings.count - 1.0));
        // The second one is a guard of a whole step.
        shape.texelSize = std::max(2.0 * shape.radius * (1.0 + static_cast<double>(settings.guard)) / usedTexels,
                                   2.0 * shape.radius / (usedTexels - 2.0 * kSnapTexels));
        shape.guard = 0.5 * shape.texelSize * usedTexels - shape.radius;
        shape.halfExtent = 0.5 * shape.texelSize * settings.resolution;
    }
    return shapes;
}

CascadePlacement CascadeLayout::Place(const LightBasis& basis, const CascadeShape& shape, const glm::dvec3& camera,
                                      const glm::dvec3& anchor) noexcept
{
    const glm::dvec3 steps = basis.Transform(camera - anchor) / GetStep(shape);
    return {std::llround(steps.x), std::llround(steps.y), std::llround(steps.z), anchor};
}

glm::dvec3 CascadeLayout::GetCenter(const LightBasis& basis, const CascadeShape& shape,
                                    const CascadePlacement& placement) noexcept
{
    return basis.Transform(placement.anchor) + GetOffset(shape, placement);
}

glm::dvec3 CascadeLayout::GetWorldCenter(const LightBasis& basis, const CascadeShape& shape,
                                         const CascadePlacement& placement) noexcept
{
    const glm::dvec3 offset = GetOffset(shape, placement);
    return placement.anchor + basis.right * offset.x + basis.up * offset.y + basis.toLight * offset.z;
}

double CascadeLayout::GetGuardUse(const LightBasis& basis, const CascadeShape& shape,
                                  const CascadePlacement& placement, const glm::dvec3& camera) noexcept
{
    const glm::dvec3 offset = glm::abs(basis.Transform(camera) - GetCenter(basis, shape, placement));
    return std::max({offset.x, offset.y, offset.z}) / shape.guard;
}

glm::mat4 CascadeLayout::MakeViewProjection(const LightBasis& basis, const CascadeShape& shape,
                                            const CascadePlacement& placement, float casterDistance,
                                            const glm::dvec3& origin) noexcept
{
    const glm::dvec3 center = GetCenter(basis, shape, placement) - basis.Transform(origin);
    const double scale = 1.0 / shape.halfExtent;
    const double depthScale = 1.0 / (static_cast<double>(casterDistance) + 2.0 * shape.halfExtent);
    const glm::dmat4 rows(glm::dvec4(basis.right * scale, -center.x * scale),
                          glm::dvec4(basis.up * scale, -center.y * scale),
                          glm::dvec4(basis.toLight * depthScale, (shape.halfExtent - center.z) * depthScale),
                          glm::dvec4(0.0, 0.0, 0.0, 1.0));
    return glm::mat4(glm::transpose(rows));
}

ShadowCascadeData CascadeLayout::MakeData(const LightBasis& basis, const CascadeShape& shape,
                                          const CascadePlacement& placement, float casterDistance,
                                          const glm::dvec3& origin, std::uint32_t slice) noexcept
{
    const glm::dvec3 center = GetCenter(basis, shape, placement) - basis.Transform(origin);
    const double depthScale = 1.0 / (static_cast<double>(casterDistance) + 2.0 * shape.halfExtent);
    ShadowCascadeData data;
    data.center = glm::vec3(center);
    data.radius = static_cast<float>(shape.radius);
    data.texelSize = static_cast<float>(shape.texelSize);
    data.depthScale = static_cast<float>(depthScale);
    data.depthOffset = static_cast<float>((shape.halfExtent - center.z) * depthScale);
    data.slice = slice;
    return data;
}

} // namespace reality::renderer
