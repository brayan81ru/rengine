#include <RealityCore/CurveParams/CurveLut.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/ParameterCurve.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace reality::core
{
namespace
{

CVar<std::int32_t> CVarCurveLutMaxTexels("sys.CurveLut.MaxTexels", 256,
                                         "Maximum texels of a curve lookup table, from 2 to 4096.");
CVar<float> CVarCurveLutMaxError("sys.CurveLut.MaxError", CurveLutDesc{}.m_maxError,
                                 "Error of a curve lookup table, relative to the range of each channel.");

// Where the error is measured: the keys, points between each pair of them, and points inside each texel interval.
constexpr int kSamplesPerKeySegment = 64;
constexpr int kSamplesPerTexel = 16;
constexpr float kJumpMargin = 1.0e-3f; // In texels, for a jump that falls on a texel.

// What a bake needs to know of its source.
struct BakeSource
{
    std::vector<float> m_keyTimes; // Sorted.
    std::vector<float> m_jumpTimes;
    float m_start = 0.0f;
    float m_end = 0.0f;
    bool m_isConstant = true;
    CurveExtrapolation m_before = CurveExtrapolation::Clamp;
    CurveExtrapolation m_after = CurveExtrapolation::Clamp;
};

template <CurveParamValue T>
void AddKeys(const ParameterCurve<T>& curve, BakeSource& source)
{
    const auto keys = curve.GetKeys();
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        source.m_keyTimes.push_back(keys[i].m_time);
        if (i > 0 && keys[i - 1].m_interpolation == CurveInterpolation::Constant && keys[i - 1].m_value != keys[i].m_value)
        {
            source.m_jumpTimes.push_back(keys[i].m_time);
        }
    }
    source.m_isConstant = source.m_isConstant && keys.size() <= 1;
}

CurveExtrapolation Normalize(CurveExtrapolation mode) noexcept
{
    return mode <= CurveExtrapolation::Mirror ? mode : CurveExtrapolation::Clamp;
}

glm::vec4 ToTexel(float value) noexcept
{
    return glm::vec4(value, 0.0f, 0.0f, 1.0f);
}

glm::vec4 ToTexel(const glm::vec2& value) noexcept
{
    return glm::vec4(value.x, value.y, 0.0f, 1.0f);
}

glm::vec4 ToTexel(const glm::vec3& value) noexcept
{
    return glm::vec4(value.x, value.y, value.z, 1.0f);
}

glm::vec4 ToTexel(const glm::vec4& value) noexcept
{
    return value;
}

// As CurveLut::Sample computes it, for times inside the table.
float TexelPosition(const CurveLutInfo& info, float time) noexcept
{
    const float x = std::clamp((time - info.m_startTime) * info.m_inverseDuration, 0.0f, 1.0f);
    return x * static_cast<float>(info.m_texelCount - 1);
}

std::size_t TexelIndex(const CurveLutInfo& info, float position) noexcept
{
    return std::min(static_cast<std::size_t>(position), static_cast<std::size_t>(info.m_texelCount - 2));
}

glm::vec4 SampleTexels(const CurveLutInfo& info, std::span<const glm::vec4> texels, float time) noexcept
{
    float x = (time - info.m_startTime) * info.m_inverseDuration;
    if (std::isnan(time) || std::isnan(x))
    {
        x = 0.0f;
    }
    else if (x < 0.0f || x > 1.0f)
    {
        const CurveExtrapolation mode = x < 0.0f ? info.m_before : info.m_after;
        if (std::isfinite(x) && mode == CurveExtrapolation::Repeat)
        {
            x = x - std::floor(x);
        }
        else if (std::isfinite(x) && mode == CurveExtrapolation::Mirror)
        {
            x = 1.0f - std::abs(1.0f - (x - 2.0f * std::floor(x / 2.0f)));
        }
        x = std::clamp(x, 0.0f, 1.0f);
    }

    const float position = x * static_cast<float>(info.m_texelCount - 1);
    const std::size_t index = TexelIndex(info, position);
    const float fraction = position - static_cast<float>(index);
    return texels[index] + (texels[index + 1] - texels[index]) * fraction;
}

float TimeAt(const BakeSource& source, std::uint32_t index, std::uint32_t count) noexcept
{
    if (index + 1 == count)
    {
        return source.m_end;
    }
    const double fraction = static_cast<double>(index) / static_cast<double>(count - 1);
    const double start = static_cast<double>(source.m_start);
    return static_cast<float>(start + (static_cast<double>(source.m_end) - start) * fraction);
}

} // namespace

CurveLutDesc CurveLut::GetConfiguredDesc()
{
    CurveLutDesc desc;
    desc.m_maxTexels = static_cast<std::uint32_t>(
        std::clamp(CVarCurveLutMaxTexels.Get(), static_cast<std::int32_t>(CurveLutDesc::kMinTexels),
                   static_cast<std::int32_t>(CurveLutDesc::kMaxTexels)));
    const float error = CVarCurveLutMaxError.Get();
    if (std::isfinite(error) && error >= 0.0f)
    {
        desc.m_maxError = error;
    }
    return desc;
}

namespace
{

// Times where the error is measured whatever the number of texels.
std::vector<float> KeySampleTimes(const BakeSource& source)
{
    std::vector<float> times;
    for (std::size_t i = 0; i < source.m_keyTimes.size(); ++i)
    {
        times.push_back(source.m_keyTimes[i]);
        if (i + 1 == source.m_keyTimes.size())
        {
            break;
        }
        const double from = static_cast<double>(source.m_keyTimes[i]);
        const double length = static_cast<double>(source.m_keyTimes[i + 1]) - from;
        for (int s = 1; s < kSamplesPerKeySegment; ++s)
        {
            times.push_back(static_cast<float>(from + length * s / kSamplesPerKeySegment));
        }
    }
    return times;
}


struct BakedLut
{
    CurveLutInfo m_info;
    std::vector<glm::vec4> m_texels;
    float m_maxError = 0.0f;
};

// The body of both Bake overloads.
template <class Evaluate>
BakedLut BakeTexels(const BakeSource& source, const CurveLutDesc& desc, const Evaluate& evaluate)
{
    const std::uint32_t maxTexels =
        std::clamp(desc.m_maxTexels, CurveLutDesc::kMinTexels, CurveLutDesc::kMaxTexels);

    BakedLut lut;
    lut.m_info.m_startTime = source.m_start;
    lut.m_info.m_before = Normalize(source.m_before);
    lut.m_info.m_after = Normalize(source.m_after);

    if (source.m_isConstant || !(source.m_end > source.m_start))
    {
        lut.m_info.m_texelCount = CurveLutDesc::kMinTexels;
        lut.m_texels.assign(CurveLutDesc::kMinTexels, evaluate(source.m_start));
        return lut;
    }

    const float inverse = static_cast<float>(1.0 / (static_cast<double>(source.m_end) - source.m_start));
    lut.m_info.m_inverseDuration = std::isfinite(inverse) ? inverse : std::numeric_limits<float>::max();

    const std::vector<float> keyTimes = KeySampleTimes(source);
    glm::vec4 lowest = evaluate(source.m_start);
    glm::vec4 highest = lowest;
    for (const float time : keyTimes)
    {
        const glm::vec4 value = evaluate(time);
        lowest = glm::min(lowest, value);
        highest = glm::max(highest, value);
    }

    // A jump only gets narrower with more texels, so a curve with one takes all of them.
    std::uint32_t count = source.m_jumpTimes.empty() ? CurveLutDesc::kMinTexels : maxTexels;
    for (;;)
    {
        lut.m_info.m_texelCount = count;
        lut.m_texels.resize(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            lut.m_texels[i] = evaluate(TimeAt(source, i, count));
        }

        std::vector<std::uint8_t> isJump(count - 1, 0);
        for (const float time : source.m_jumpTimes)
        {
            const float position = TexelPosition(lut.m_info, time);
            const std::size_t index = TexelIndex(lut.m_info, position);
            isJump[index] = 1;
            if (index > 0 && position - static_cast<float>(index) < kJumpMargin)
            {
                isJump[index - 1] = 1;
            }
        }

        float error = 0.0f;
        const auto measure = [&](float time)
        {
            if (isJump[TexelIndex(lut.m_info, TexelPosition(lut.m_info, time))] != 0)
            {
                return;
            }
            const glm::vec4 exact = evaluate(time);
            const glm::vec4 sampled = SampleTexels(lut.m_info, lut.m_texels, time);
            for (glm::length_t c = 0; c < 4; ++c)
            {
                const float difference = std::abs(sampled[c] - exact[c]);
                if (difference > 0.0f)
                {
                    const float range = highest[c] - lowest[c];
                    error = std::max(error,
                                     difference / (range > 0.0f ? range : std::max(std::abs(exact[c]), 1.0f)));
                }
            }
        };

        for (const float time : keyTimes)
        {
            measure(time);
        }
        const std::uint32_t samples = (count - 1) * kSamplesPerTexel + 1;
        for (std::uint32_t i = 0; i < samples; ++i)
        {
            measure(TimeAt(source, i, samples));
        }

        lut.m_maxError = error;
        if (count >= maxTexels || error <= desc.m_maxError)
        {
            return lut;
        }
        count = std::min(count * 2, maxTexels);
    }
}

} // namespace

template <CurveParamValue T>
CurveLut CurveLut::Bake(const ParameterCurve<T>& curve, const CurveLutDesc& desc)
{
    BakeSource source;
    AddKeys(curve, source);
    source.m_start = curve.GetStartTime();
    source.m_end = curve.GetEndTime();
    source.m_before = curve.GetExtrapolationBefore();
    source.m_after = curve.GetExtrapolationAfter();
    BakedLut baked = BakeTexels(source, desc, [&curve](float time) { return ToTexel(curve.Evaluate(time)); });

    CurveLut lut;
    lut.m_info = baked.m_info;
    lut.m_texels = std::move(baked.m_texels);
    lut.m_maxError = baked.m_maxError;
    return lut;
}

CurveLut CurveLut::Bake(const ColorGradient& gradient, const CurveLutDesc& desc)
{
    BakeSource source;
    AddKeys(gradient.m_color, source);
    AddKeys(gradient.m_opacity, source);
    std::ranges::sort(source.m_keyTimes);
    source.m_start = gradient.GetStartTime();
    source.m_end = gradient.GetEndTime();
    const bool hasColors = !gradient.m_color.GetKeys().empty();
    source.m_before = hasColors ? gradient.m_color.GetExtrapolationBefore() : gradient.m_opacity.GetExtrapolationBefore();
    source.m_after = hasColors ? gradient.m_color.GetExtrapolationAfter() : gradient.m_opacity.GetExtrapolationAfter();
    BakedLut baked = BakeTexels(source, desc, [&gradient](float time) { return gradient.Evaluate(time); });

    CurveLut lut;
    lut.m_info = baked.m_info;
    lut.m_texels = std::move(baked.m_texels);
    lut.m_maxError = baked.m_maxError;
    return lut;
}

glm::vec4 CurveLut::Sample(float time) const noexcept
{
    return SampleTexels(m_info, m_texels, time);
}

template CurveLut CurveLut::Bake(const ParameterCurve<float>& curve, const CurveLutDesc& desc);
template CurveLut CurveLut::Bake(const ParameterCurve<glm::vec2>& curve, const CurveLutDesc& desc);
template CurveLut CurveLut::Bake(const ParameterCurve<glm::vec3>& curve, const CurveLutDesc& desc);
template CurveLut CurveLut::Bake(const ParameterCurve<glm::vec4>& curve, const CurveLutDesc& desc);

} // namespace reality::core
