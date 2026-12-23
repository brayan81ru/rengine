#include "ForwardPlus/PunctualLightList.h"

#include "ForwardPlus/PunctualLightDistance.h"
#include "RendererLogCategories.h"
#include "Shadows/LocalShadowView.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Math/Frustum.h>
#include <RealityCore/Math/WorldOrigin.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
#include <cmath>

namespace reality::renderer
{
namespace
{

// So that the squares fit in 32 bits. Nothing is seen at 1000 km.
constexpr float kMaxRange = 1.0e6f;
// Of Filament, LightManager: a sharper edge than this difference of cosines is a step.
constexpr float kMinCosineDifference = 1.0f / 1024.0f;

PunctualLightData MakeData(const PunctualLightProxy& light, const glm::vec3& position, float exposure) noexcept
{
    PunctualLightData data;
    data.position = position;
    data.range = std::min(light.range, kMaxRange);
    data.inverseSquaredRange = 1.0f / (data.range * data.range);
    data.intensity = light.color * (light.intensity * exposure);
    data.direction = light.direction;
    if (light.type == PunctualLightType::Spot)
    {
        data.cosOuterAngle = std::cos(light.outerAngle);
        data.sinOuterAngle = std::sin(light.outerAngle);
        data.angleScale = 1.0f / std::max(std::cos(light.innerAngle) - data.cosOuterAngle, kMinCosineDifference);
        data.angleOffset = -data.cosOuterAngle * data.angleScale;
    }
    return data;
}

// Those that contain the camera go first, and then those that give the most illuminance there without their window.
bool IsMoreImportant(const PunctualLightData& a, const PunctualLightData& b) noexcept
{
    const float aDistance = glm::dot(a.position, a.position);
    const float bDistance = glm::dot(b.position, b.position);
    const bool isAInside = aDistance < a.range * a.range;
    const bool isBInside = bDistance < b.range * b.range;
    if (isAInside != isBInside)
    {
        return isAInside;
    }
    const auto getLargest = [](const glm::vec3& v) { return std::max({v.x, v.y, v.z}); };
    // a / aDistance > b / bDistance, without dividing by zero.
    return getLargest(a.intensity) * bDistance > getLargest(b.intensity) * aDistance;
}

} // namespace

void PunctualLightList::Build(const SceneProxy& scene, const RelativeCamera& camera,
                              const PunctualLightDistance& distance, std::span<const std::uint32_t> shadowOfLight)
{
    m_lights.clear();
    const core::WorldOrigin origin(camera.origin);
    const core::Frustum frustum(camera.viewProjection);
    for (std::size_t i = 0; i < scene.punctualLights.size(); ++i)
    {
        const PunctualLightProxy& light = scene.punctualLights[i];
        if (!(light.intensity > 0.0f) || !(light.range > 0.0f))
        {
            continue;
        }
        const glm::vec3 position = origin.ToRelative(light.position);
        if (frustum.IntersectsSphere(position, std::min(light.range, kMaxRange)))
        {
            const float fade = distance.GetLightFade(light, camera.origin);
            if (fade <= 0.0f)
            {
                continue;
            }
            PunctualLightData& data = m_lights.emplace_back(MakeData(light, position, camera.exposure * fade));
            data.shadow = i < shadowOfLight.size() ? shadowOfLight[i] : LocalShadowView::kNoShadow;
        }
    }
    if (m_lights.size() <= kMaxLights)
    {
        return;
    }

    if (!m_isLimitReported)
    {
        m_isLimitReported = true;
        REALITY_LOG(LogRenderer, Warning, "{} point and spot lights in the view: only the {} most important are used",
                    m_lights.size(), kMaxLights);
    }
    // Stable, so that equal ones do not change from frame to frame.
    std::vector<std::uint32_t> order(m_lights.size());
    for (std::uint32_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::ranges::stable_sort(order, [this](std::uint32_t a, std::uint32_t b) {
        return IsMoreImportant(m_lights[a], m_lights[b]);
    });
    order.resize(kMaxLights);
    std::ranges::sort(order); // The one of the scene again. An index is never less than its new place.
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        m_lights[i] = m_lights[order[i]];
    }
    m_lights.resize(kMaxLights);
}

} // namespace reality::renderer
