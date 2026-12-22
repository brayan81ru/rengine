#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/CurveLut.h>
#include <RealityCore/CurveParams/CurveTangents.h>
#include <RealityCore/CurveParams/ParameterCurve.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

using namespace reality::core;

namespace
{

ParameterCurve<float> Smooth()
{
    std::vector<CurveKey<float>> keys;
    for (const auto& [time, value] : {std::pair{0.0f, 0.0f}, {0.3f, 4.0f}, {1.1f, -2.0f}, {2.0f, 1.0f}})
    {
        keys.push_back({.m_time = time, .m_value = value, .m_interpolation = CurveInterpolation::Cubic});
    }
    CurveTangents<float>::ComputeSmooth(keys);
    ParameterCurve<float> curve;
    REQUIRE(curve.SetKeys(std::move(keys)));
    return curve;
}

// Worst difference between the curve and its table, relative to the range of the curve.
float WorstError(const ParameterCurve<float>& curve, const CurveLut& lut, float from, float to, float skipNear = -1e9f,
                 float skipWidth = 0.0f)
{
    float low = curve.Evaluate(curve.GetStartTime());
    float high = low;
    float worst = 0.0f;
    for (int i = 0; i <= 20011; ++i)
    {
        const float time = from + (to - from) * static_cast<float>(i) / 20011.0f;
        const float value = curve.Evaluate(time);
        low = std::min(low, value);
        high = std::max(high, value);
        if (std::abs(time - skipNear) > skipWidth)
        {
            worst = std::max(worst, std::abs(lut.Sample(time).x - value));
        }
    }
    return worst / (high - low);
}

} // namespace

TEST_CASE("CurveLut: the CPU curve and the table agree within the reported error")
{
    const ParameterCurve<float> curve = Smooth();
    std::uint32_t previous = 0;
    for (const float maxError : {0.05f, 0.002f, 0.0001f})
    {
        CAPTURE(maxError);
        const CurveLut lut = CurveLut::Bake(curve, {.m_maxTexels = 4096, .m_maxError = maxError});
        const std::uint32_t count = lut.GetInfo().m_texelCount;
        CHECK(count > previous);
        CHECK((count & (count - 1)) == 0);
        CHECK(lut.GetTexels().size() == count);
        CHECK(lut.GetMaxError() <= maxError);
        CHECK(WorstError(curve, lut, 0.0f, 2.0f) <= lut.GetMaxError() * 1.02f);
        previous = count;
    }

    const CurveLut limited = CurveLut::Bake(curve, {.m_maxTexels = 10, .m_maxError = 1e-6f});
    CHECK(limited.GetInfo().m_texelCount == 10);
    CHECK(limited.GetMaxError() > 1e-6f);
    CHECK(WorstError(curve, limited, 0.0f, 2.0f) <= limited.GetMaxError() * 1.02f);
    CHECK(CurveLut::Bake(curve, {.m_maxTexels = 0, .m_maxError = 0.0f}).GetInfo().m_texelCount == 2);
    CHECK(CurveLut::Bake(curve, {.m_maxTexels = 1000000, .m_maxError = 0.0f}).GetInfo().m_texelCount == 4096);
}

TEST_CASE("CurveLut: zero and one keys")
{
    ParameterCurve<glm::vec2> curve;
    const CurveLut empty = CurveLut::Bake(curve, {});
    CHECK(empty.GetInfo().m_texelCount == 2);
    CHECK(empty.GetInfo().m_inverseDuration == 0.0f);
    CHECK(empty.Sample(5.0f) == glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));

    REQUIRE(curve.AddKey({.m_time = 3.0f, .m_value = glm::vec2(2.0f, -1.0f)}));
    curve.SetExtrapolation(CurveExtrapolation::Repeat, CurveExtrapolation::Mirror);
    const CurveLut one = CurveLut::Bake(curve, {});
    for (const float time : {-std::numeric_limits<float>::infinity(), 0.0f, 3.0f, 100.0f,
                             std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        CHECK(one.Sample(time) == glm::vec4(2.0f, -1.0f, 0.0f, 1.0f));
    }
    CHECK(one.GetMaxError() == 0.0f);

    ParameterCurve<glm::vec4> four;
    REQUIRE(four.AddKey({.m_value = glm::vec4(1.0f, 2.0f, 3.0f, 4.0f)}));
    CHECK(CurveLut::Bake(four, {}).Sample(0.0f) == glm::vec4(1.0f, 2.0f, 3.0f, 4.0f));
}

TEST_CASE("CurveLut: extrapolations as in the curve")
{
    ParameterCurve<float> curve = Smooth();
    for (const auto mode : {CurveExtrapolation::Clamp, CurveExtrapolation::Repeat, CurveExtrapolation::Mirror})
    {
        CAPTURE(static_cast<int>(mode));
        curve.SetExtrapolation(mode, mode);
        const CurveLut lut = CurveLut::Bake(curve, {.m_maxTexels = 4096, .m_maxError = 0.001f});
        CHECK(lut.GetInfo().m_before == mode);
        CHECK(lut.GetInfo().m_after == mode);
        // With Repeat the curve jumps at each period, as its ends differ.
        if (mode != CurveExtrapolation::Repeat)
        {
            CHECK(WorstError(curve, lut, -7.0f, 9.0f) <= 0.0011f);
        }
        else
        {
            for (const float time : {-6.7f, -1.1f, 2.4f, 5.3f, 8.9f})
            {
                CHECK(lut.Sample(time).x == doctest::Approx(curve.Evaluate(time)).epsilon(0.01));
            }
        }
    }
}

TEST_CASE("CurveLut: a jump is a ramp one texel wide")
{
    ParameterCurve<float> curve;
    REQUIRE(curve.SetKeys({{.m_time = 0.0f, .m_value = 0.0f, .m_interpolation = CurveInterpolation::Constant},
                           {.m_time = 0.37f, .m_value = 1.0f},
                           {.m_time = 1.0f, .m_value = 2.0f}}));
    const CurveLut lut = CurveLut::Bake(curve, {.m_maxTexels = 128, .m_maxError = 0.002f});
    CHECK(lut.GetInfo().m_texelCount == 128);
    CHECK(lut.GetMaxError() <= 0.002f);
    CHECK(WorstError(curve, lut, 0.0f, 1.0f, 0.37f, 1.0f / 127.0f) <= lut.GetMaxError() * 1.02f + 1e-6f);
}

TEST_CASE("CurveLut: a gradient whose curves have different limits")
{
    ColorGradient gradient;
    REQUIRE(gradient.m_color.SetKeys({{.m_time = 0.0f, .m_value = glm::vec3(1.0f, 0.0f, 0.0f)},
                                      {.m_time = 1.0f, .m_value = glm::vec3(0.0f, 4.0f, 0.0f)}}));
    REQUIRE(gradient.m_opacity.SetKeys({{.m_time = 0.5f, .m_value = 0.0f}, {.m_time = 2.0f, .m_value = 1.0f}}));
    gradient.m_color.SetExtrapolation(CurveExtrapolation::Clamp, CurveExtrapolation::Clamp);
    const CurveLut lut = CurveLut::Bake(gradient, {});
    CHECK(lut.GetInfo().m_startTime == 0.0f);
    CHECK(lut.GetInfo().m_inverseDuration == 0.5f);
    CHECK(lut.GetMaxError() <= 0.002f);
    for (int i = -100; i <= 300; ++i)
    {
        const float time = static_cast<float>(i) / 100.0f;
        const glm::vec4 difference = glm::abs(lut.Sample(time) - gradient.Evaluate(time));
        CHECK(std::max({difference.r, difference.g / 4.0f, difference.b, difference.a}) <= 0.0021f);
    }

    ColorGradient onlyOpacity;
    REQUIRE(onlyOpacity.m_opacity.SetKeys({{.m_time = 0.0f}, {.m_time = 1.0f, .m_value = 1.0f}}));
    onlyOpacity.m_opacity.SetExtrapolation(CurveExtrapolation::Mirror, CurveExtrapolation::Repeat);
    const CurveLut opacity = CurveLut::Bake(onlyOpacity, {});
    CHECK(opacity.GetInfo().m_before == CurveExtrapolation::Mirror);
    CHECK(opacity.GetInfo().m_after == CurveExtrapolation::Repeat);
}

TEST_CASE("CurveLut: the configured description comes from the CVars")
{
    CurveLutDesc desc = CurveLut::GetConfiguredDesc();
    CHECK(desc.m_maxTexels == 256);
    CHECK(desc.m_maxError == CurveLutDesc{}.m_maxError);

    CVarRegistry& registry = CVarRegistry::Get();
    registry.SetFromText("sys.CurveLut.MaxTexels", "100000", CVarLayer::Runtime);
    registry.SetFromText("sys.CurveLut.MaxError", "-1", CVarLayer::Runtime);
    desc = CurveLut::GetConfiguredDesc();
    CHECK(desc.m_maxTexels == 4096);
    CHECK(desc.m_maxError == CurveLutDesc{}.m_maxError);
    registry.Clear("sys.CurveLut.MaxTexels", CVarLayer::Runtime);
    registry.Clear("sys.CurveLut.MaxError", CVarLayer::Runtime);
}
