#include "Shadows/LocalShadowPlanner.h"

#include "ForwardPlus/PunctualLightDistance.h"
#include "Shadows/LocalShadowLayout.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Math/Frustum.h>
#include <RealityRenderer/Scene/PunctualLightProxy.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>

namespace reality::renderer
{
namespace
{

constexpr float kCutoffBand = 1.3f; // The shadows fade in from the cutoff to this many times it.
constexpr float kMinPixelsBand = 2.0f;
constexpr float kNearestRangeFraction = 0.1f; // Nearer than this part of its range, a light is not more important.

// Texels for each tangent of each side, from kMinSide on.
using Focals = std::array<float, std::bit_width(LocalShadowSettings::kMaxSide / LocalShadowSettings::kMinSide)>;

float SmoothStep(float low, float high, float value) noexcept
{
    const float t = high > low ? std::clamp((value - low) / (high - low), 0.0f, 1.0f) : (value >= low ? 1.0f : 0.0f);
    return t * t * (3.0f - 2.0f * t);
}

// What the light reaches: its sphere or, for a spot, the smallest one around its cone. The angles are those of a cone, which is
// less than half of a sphere.
bool IsInView(const core::Frustum& frustum, const PunctualLightProxy& light, const glm::dvec3& camera) noexcept
{
    glm::vec3 center(light.position - camera);
    float radius = light.range;
    if (light.type == PunctualLightType::Spot)
    {
        constexpr float kHalfOfRight = 0.785398f;
        const float cosine = std::cos(light.outerAngle);
        const bool isNarrow = light.outerAngle < kHalfOfRight;
        const float offset = isNarrow ? light.range / (2.0f * cosine) : light.range * cosine;
        radius = isNarrow ? offset : light.range * std::sin(light.outerAngle);
        center += light.direction * offset;
    }
    return frustum.IntersectsSphere(center, radius);
}

std::uint32_t ChooseSide(const Focals& focals, float needed, std::uint32_t previous, const LocalShadowSettings& settings)
{
    const auto getFocal = [&](std::uint32_t side) {
        return focals[static_cast<std::size_t>(std::countr_zero(side) - std::countr_zero(LocalShadowSettings::kMinSide))];
    };
    std::uint32_t side = LocalShadowSettings::kMinSide;
    while (side < settings.maxSide && getFocal(side) < needed)
    {
        side *= 2;
    }
    if (previous == 0 || previous > settings.maxSide || previous == side)
    {
        return side;
    }
    const float band = 1.0f + settings.hysteresis;
    const bool isTooSmall = needed > getFocal(previous) * band;
    const bool isTooLarge = previous > LocalShadowSettings::kMinSide && needed * band < getFocal(previous / 2);
    return isTooSmall || isTooLarge ? side : previous;
}

} // namespace

std::span<const LocalShadowRequest> LocalShadowPlanner::Update(std::span<const PunctualLightProxy> lights,
                                                               const RelativeCamera& camera, float focalPixels,
                                                               const LocalShadowSettings& settings,
                                                               const ShadowFilterSettings& filter,
                                                               const PunctualLightDistance& distance)
{
    ++m_frame;
    const bool isOnlyTurning = camera.origin == m_camera && focalPixels == m_focalPixels;
    m_camera = camera.origin;
    m_focalPixels = focalPixels;
    m_candidates.clear();
    m_requests.clear();
    const core::Frustum frustum(camera.viewProjection);
    const bool hasWideTiles = filter.filter == ShadowFilter::Pcss && filter.isUsingFarLayer;
    const auto getTexels = [&](std::uint32_t side, std::uint32_t faceCount) {
        const std::uint32_t wide =
            hasWideTiles && side >= LocalShadowLayout::kMinSideWithWide ? LocalShadowLayout::kWideSide : 0;
        return faceCount * (std::uint64_t{side} * side + std::uint64_t{wide} * wide);
    };

    // The border does not depend on the angle, only on whether there is more than one face.
    std::array<Focals, 2> focals{};
    for (std::size_t i = 0; i < 2; ++i)
    {
        LocalShadowShape shape;
        shape.faceCount = i == 0 ? 1 : LocalShadowShape::kMaxFaces;
        for (std::size_t level = 0; level < focals[i].size(); ++level)
        {
            const std::uint32_t side = LocalShadowSettings::kMinSide << level;
            focals[i][level] = LocalShadowLayout::GetFocal(shape, side,
                                                           LocalShadowLayout::GetBorder(shape, side, settings, filter));
        }
    }

    for (std::uint32_t i = 0; i < lights.size() && settings.maxLights > 0; ++i)
    {
        const PunctualLightProxy& light = lights[i];
        if (!light.isCastingShadows || !(light.range > 0.0f) || distance.GetLightFade(light, camera.origin) <= 0.0f)
        {
            continue;
        }
        const float toCamera = static_cast<float>(glm::length(light.position - camera.origin));
        const float importance = light.range * focalPixels / std::max(toCamera, kNearestRangeFraction * light.range);
        const float strength = SmoothStep(settings.minPixels, kMinPixelsBand * settings.minPixels, importance)
            * distance.GetShadowFade(light, camera.origin);
        if (strength <= 0.0f)
        {
            continue;
        }
        State& state = m_states[light.objectId];
        const bool isRepeated = state.frame == m_frame;
        REALITY_ASSERT_MSG(!isRepeated, "Two lights with shadows have the same PunctualLightProxy::objectId");
        if (isRepeated)
        {
            continue;
        }
        if (state.frame + 1 != m_frame)
        {
            state = {};
        }
        state.frame = m_frame;

        const LocalShadowShape shape = LocalShadowLayout::MakeShape(light, settings);
        Candidate& candidate = m_candidates.emplace_back();
        candidate.state = &state;
        candidate.objectId = light.objectId;
        candidate.light = i;
        candidate.faceCount = shape.faceCount;
        candidate.importance = importance;
        candidate.strength = strength;
        candidate.isVisible = light.intensity > 0.0f && IsInView(frustum, light, camera.origin);
        const float needed = 0.5f * importance * settings.resolutionScale * shape.tanHalfAngle;
        const std::uint32_t wanted = ChooseSide(focals[shape.faceCount == 1 ? 0 : 1], needed, state.wanted, settings);
        candidate.isKept = isOnlyTurning && state.isVisible && state.used != 0 && candidate.isVisible
            && wanted == state.wanted;
        candidate.isReturning = isOnlyTurning && state.wasSeen && !state.isVisible;
        state.wanted = wanted;
    }
    std::erase_if(m_states, [this](const auto& entry) { return entry.second.frame != m_frame; });

    std::ranges::sort(m_candidates, [](const Candidate& a, const Candidate& b) {
        if (a.isVisible != b.isVisible)
        {
            return a.isVisible;
        }
        return a.importance != b.importance ? a.importance > b.importance : a.objectId < b.objectId;
    });
    const auto visibleEnd = std::ranges::find(m_candidates, false, &Candidate::isVisible);
    std::span<Candidate> visible(m_candidates.begin(), visibleEnd);
    const std::uint64_t capacity = std::uint64_t{settings.atlasSize} * settings.atlasSize * settings.atlasPages;
    const std::uint64_t budget = capacity / 8 * 7;
    const std::uint64_t growBudget = capacity / 4 * 3;

    // The strength of those that are near the limit.
    float cutoff = 0.0f;
    std::uint64_t smallest = 0;
    for (std::size_t i = 0; i < visible.size(); ++i)
    {
        smallest += getTexels(LocalShadowSettings::kMinSide, visible[i].faceCount);
        if (i == settings.maxLights || smallest > budget)
        {
            cutoff = visible[i].importance;
            break;
        }
    }
    const float step = 1.0f / static_cast<float>(std::max(settings.blendFrames, 1u));
    for (Candidate& candidate : visible)
    {
        State& state = *candidate.state;
        const float rank = cutoff > 0.0f ? SmoothStep(cutoff, kCutoffBand * cutoff, candidate.importance) : 1.0f;
        state.rank = state.isVisible ? std::clamp(rank, state.rank - step, state.rank + step) : rank;
        state.isVisible = true;
        state.wasSeen = true;
    }
    visible = visible.first(static_cast<std::size_t>(
        std::ranges::stable_partition(visible, [](const Candidate& candidate) { return candidate.state->rank > 0.0f; })
            .begin()
        - visible.begin()));

    // Halves from the least important one until everything fits. false: it does not, with everything at the smallest.
    std::uint64_t used = 0;
    const auto shrink = [&](std::uint64_t limit, auto&& canShrink) {
        for (std::size_t i = visible.size(); i-- > 0 && used > limit;)
        {
            Candidate& candidate = visible[i];
            while (canShrink(candidate) && candidate.side > LocalShadowSettings::kMinSide && used > limit)
            {
                used -= getTexels(candidate.side, candidate.faceCount);
                candidate.side /= 2;
                used += getTexels(candidate.side, candidate.faceCount);
            }
        }
    };
    const auto start = [&] {
        used = 0;
        for (Candidate& candidate : visible)
        {
            // While turning, also a light that comes back has what it had: its map may still be there.
            candidate.side = isOnlyTurning && candidate.state->used != 0
                ? std::min(candidate.state->used, candidate.state->wanted)
                : candidate.state->wanted;
            used += getTexels(candidate.side, candidate.faceCount);
        }
    };
    start();
    // A light that is seen for the first time leaves part of the room for the next ones, so that they do not have to take it
    // from anyone. One that comes back may have what it had.
    const auto isNew = [](const Candidate& candidate) { return !candidate.isReturning && !candidate.isKept; };
    const auto isChangeable = [](const Candidate& candidate) { return !candidate.isKept; };
    const auto isAny = [](const Candidate&) { return true; };
    shrink(isOnlyTurning ? growBudget : budget, isNew);
    shrink(budget, isChangeable);
    shrink(budget, isAny);
    if (!isOnlyTurning)
    {
        m_largerSides.clear();
        for (const Candidate& candidate : visible)
        {
            m_largerSides.push_back(candidate.side);
        }
        start();
        shrink(growBudget, isAny);
        for (std::size_t i = 0; i < visible.size(); ++i)
        {
            // The one that it had, while it is between both.
            const std::uint32_t previous = visible[i].state->used;
            if (previous != 0)
            {
                visible[i].side = std::clamp(previous, visible[i].side, m_largerSides[i]);
            }
        }
    }

    for (const Candidate& candidate : visible)
    {
        candidate.state->used = candidate.side;
        m_requests.push_back(
            {candidate.light, candidate.side, candidate.state->wanted, candidate.strength * candidate.state->rank, true});
    }
    std::size_t hiddenCount = 0;
    for (auto candidate = visibleEnd;
         candidate != m_candidates.end() && hiddenCount < LocalShadowSettings::kMaxLights; ++candidate, ++hiddenCount)
    {
        State& state = *candidate->state;
        state.isVisible = false;
        state.rank = 1.0f;
        // What it had, so as not to draw it again for nothing, unless its size has changed.
        if (state.used == 0 || state.used > state.wanted || !isOnlyTurning)
        {
            state.used = state.wanted;
        }
        m_requests.push_back({candidate->light, state.used, state.wanted, candidate->strength, false});
    }
    return m_requests;
}

} // namespace reality::renderer
