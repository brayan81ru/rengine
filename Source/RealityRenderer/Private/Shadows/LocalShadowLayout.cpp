#include "Shadows/LocalShadowLayout.h"

#include "ShaderTypes/LocalShadowData.h"
#include "ShaderTypes/LocalShadowFaceData.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/ShadowFilterSettings.h"
#include "Shadows/ShadowTile.h"

#include <RealityRenderer/Scene/PunctualLightProxy.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace reality::renderer
{
namespace
{

// So that the squares fit in 32 bits, as PunctualLightList.
constexpr float kMaxRange = 1.0e6f;
constexpr float kMinHalfAngle = 0.0087266f; // Radians: half a degree.
// The pixels of the smallest light: with r.Shadows.Local.MinPixels = 0 there would be no limit for their size.
constexpr float kLeastPixels = 8.0f;

// A place seen from the light, in the axes of a face: x right, y up and z forward.
glm::dvec3 ToFace(const LightBasis& basis, const glm::dvec3& fromLight) noexcept
{
    const glm::dvec3 result = basis.Transform(fromLight);
    return {result.x, result.y, -result.z};
}

double GetDepthScale(const LocalShadowShape& shape) noexcept
{
    const double range = shape.range;
    return shape.nearPlane * range / (range - shape.nearPlane);
}

double GetDepthOffset(const LocalShadowShape& shape) noexcept
{
    return -static_cast<double>(shape.nearPlane) / (static_cast<double>(shape.range) - shape.nearPlane);
}

} // namespace

LocalShadowShape LocalShadowLayout::MakeShape(const PunctualLightProxy& light,
                                              const LocalShadowSettings& settings) noexcept
{
    LocalShadowShape shape;
    shape.position = light.position;
    shape.range = std::min(light.range, kMaxRange);
    shape.nearPlane = std::min(std::max(settings.nearPlane, light.sourceRadius), 0.5f * shape.range);
    if (light.type == PunctualLightType::Spot)
    {
        const LightBasis basis = LightBasis::FromDirection(light.direction);
        shape.right = basis.right;
        shape.up = basis.up;
        shape.forward = -basis.toLight;
        const bool isPlane = light.outerAngle <= kMaxPlaneHalfAngle;
        shape.faceCount = isPlane ? 1 : 5;
        shape.tanHalfAngle = isPlane ? std::tan(std::max(light.outerAngle, kMinHalfAngle)) : 1.0f;
    }
    return shape;
}

float LocalShadowLayout::GetMaxRadius(std::uint32_t side, const ShadowFilterSettings& filter) noexcept
{
    return std::min(filter.maxRadius, static_cast<float>(side) * 3.0f / 32.0f);
}

std::uint32_t LocalShadowLayout::GetBorder(const LocalShadowShape& shape, std::uint32_t side,
                                           const LocalShadowSettings& settings,
                                           const ShadowFilterSettings& filter) noexcept
{
    ShadowFilterSettings used = filter;
    used.maxRadius = GetMaxRadius(side, filter);
    const float blend = shape.faceCount > 1 ? settings.faceBlend : 0.0f;
    return static_cast<std::uint32_t>(std::ceil(used.GetReach() + blend)) + kFilterMargin;
}

float LocalShadowLayout::GetFocal(const LocalShadowShape& shape, std::uint32_t side, std::uint32_t border) noexcept
{
    return (0.5f * static_cast<float>(side) - static_cast<float>(border)) / shape.tanHalfAngle;
}

LightBasis LocalShadowLayout::GetFaceBasis(const LocalShadowShape& shape, std::uint32_t face) noexcept
{
    switch (face)
    {
    case 1:
        return {-shape.forward, shape.up, -shape.right};
    case 2:
        return {shape.forward, shape.up, shape.right};
    case 3:
        return {shape.right, -shape.forward, -shape.up};
    case 4:
        return {shape.right, shape.forward, shape.up};
    case 5:
        return {-shape.right, shape.up, shape.forward};
    default:
        return {shape.right, shape.up, -shape.forward};
    }
}

glm::mat4 LocalShadowLayout::MakeViewProjection(const LocalShadowShape& shape, std::uint32_t face, std::uint32_t side,
                                                float focal, const glm::dvec3& origin) noexcept
{
    const LightBasis basis = GetFaceBasis(shape, face);
    const glm::dvec3 forward = -basis.toLight;
    const glm::dvec3 light = shape.position - origin;
    const double scale = 2.0 * focal / static_cast<double>(side);
    const double depthScale = GetDepthScale(shape);
    const double depthOffset = GetDepthOffset(shape);
    const double distance = -glm::dot(forward, light);
    const glm::dmat4 rows(glm::dvec4(basis.right * scale, -glm::dot(basis.right, light) * scale),
                          glm::dvec4(basis.up * scale, -glm::dot(basis.up, light) * scale),
                          glm::dvec4(forward * depthOffset, distance * depthOffset + depthScale),
                          glm::dvec4(forward, distance));
    return glm::mat4(glm::transpose(rows));
}

TexelRect LocalShadowLayout::FindRect(const LocalShadowShape& shape, std::uint32_t face, const ShadowTile& tile,
                                      float focal, const core::Aabb& bounds, const glm::dvec3& origin) noexcept
{
    const glm::dvec3 minimum = glm::dvec3(bounds.GetMin()) + origin - shape.position;
    const glm::dvec3 maximum = glm::dvec3(bounds.GetMax()) + origin - shape.position;
    const glm::dvec3 nearest = glm::clamp(glm::dvec3(0.0), minimum, maximum);
    if (glm::dot(nearest, nearest) > static_cast<double>(shape.range) * shape.range)
    {
        return {}; // It only hides what the light does not reach.
    }

    const LightBasis basis = GetFaceBasis(shape, face);
    const double half = 0.5 * tile.side;
    const double tangent = half / focal; // With the border.
    glm::dvec2 low(std::numeric_limits<double>::max());
    glm::dvec2 high(std::numeric_limits<double>::lowest());
    bool isCrossingNear = false;
    bool isInFront = false;
    std::uint32_t outside = 0xF; // Planes that have all the corners out: left, right, top and bottom.
    for (int corner = 0; corner < 8; ++corner)
    {
        const glm::dvec3 place = ToFace(basis, {(corner & 1) != 0 ? maximum.x : minimum.x,
                                                (corner & 2) != 0 ? maximum.y : minimum.y,
                                                (corner & 4) != 0 ? maximum.z : minimum.z});
        const double edge = tangent * place.z;
        outside &= (place.x < -edge ? 1u : 0u) | (place.x > edge ? 2u : 0u) | (place.y > edge ? 4u : 0u)
            | (place.y < -edge ? 8u : 0u);
        if (place.z < shape.nearPlane)
        {
            isCrossingNear = true;
            continue;
        }
        isInFront = true;
        const glm::dvec2 texel = glm::dvec2(place.x, -place.y) * (focal / place.z);
        low = glm::min(low, texel);
        high = glm::max(high, texel);
    }
    if (!isInFront || outside != 0)
    {
        return {};
    }
    if (isCrossingNear)
    {
        return tile.GetRect(); // Its projection is not that of its corners.
    }
    low = glm::max(glm::floor(low + half) - 1.0, glm::dvec2(0.0));
    high = glm::min(glm::ceil(high + half) + 1.0, glm::dvec2(tile.side));
    if (low.x >= high.x || low.y >= high.y)
    {
        return {};
    }
    return {tile.left + static_cast<std::uint32_t>(low.x), tile.top + static_cast<std::uint32_t>(low.y),
            tile.left + static_cast<std::uint32_t>(high.x), tile.top + static_cast<std::uint32_t>(high.y)};
}

LocalShadowData LocalShadowLayout::MakeData(const LocalShadowShape& shape, float sourceRadius,
                                            const glm::dvec3& origin) noexcept
{
    LocalShadowData data;
    data.position = glm::vec3(shape.position - origin);
    data.depthScale = static_cast<float>(GetDepthScale(shape));
    data.right = glm::vec3(shape.right);
    data.depthOffset = static_cast<float>(GetDepthOffset(shape));
    data.up = glm::vec3(shape.up);
    data.sourceRadius = sourceRadius;
    data.forward = glm::vec3(shape.forward);
    data.faceCount = shape.faceCount;
    return data;
}

LocalShadowFaceData LocalShadowLayout::MakeFaceData(const LocalShadowShape& shape, const ShadowTile& tile,
                                                    std::uint32_t neededSide, float focal, std::uint32_t slice, const LocalShadowSettings& settings,
                                                    const ShadowFilterSettings& filter, float maxErrorPixels) noexcept
{
    LocalShadowFaceData data;
    data.center = glm::vec2(static_cast<float>(tile.left) + 0.5f * static_cast<float>(tile.side),
                            static_cast<float>(tile.top) + 0.5f * static_cast<float>(tile.side));
    data.focal = focal;
    data.slice = slice;
    data.maxRadius = GetMaxRadius(tile.side, filter);
    float pixelSize = shape.range / std::max(settings.minPixels, kLeastPixels);
    if (neededSide > LocalShadowSettings::kMinSide)
    {
        const std::uint32_t half = neededSide / 2;
        const float halfFocal = GetFocal(shape, half, GetBorder(shape, half, settings, filter));
        pixelSize = std::min(pixelSize, settings.resolutionScale * shape.range * (1.0f + settings.hysteresis)
                                            / (2.0f * halfFocal));
    }
    data.receiverError = maxErrorPixels * pixelSize;
    return data;
}

} // namespace reality::renderer
