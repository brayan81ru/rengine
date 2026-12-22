#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/CurveParamTypes.h>
#include <RealityCore/CurveParams/CurveTangents.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include "AllocationCounter.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

using namespace reality::core;

namespace
{

using Key = CurveKey<float>;

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

ParameterCurve<float> MakeCurve(std::vector<Key> keys)
{
    ParameterCurve<float> curve;
    REQUIRE(curve.SetKeys(std::move(keys)));
    return curve;
}

} // namespace

TEST_CASE("ParameterCurve: without keys, with one, and NaN times")
{
    ParameterCurve<float> curve;
    CHECK(curve.Evaluate(3.0f) == 0.0f);
    CHECK(curve.GetStartTime() == 0.0f);
    CHECK(curve.GetEndTime() == 0.0f);
    CHECK(curve.IsValid());

    REQUIRE(curve.AddKey({.m_time = 2.0f, .m_value = 7.0f}));
    curve.SetExtrapolation(CurveExtrapolation::Repeat, CurveExtrapolation::Mirror);
    for (const float time : {-kInfinity, -1.0f, 2.0f, 9.0f, kInfinity, kNaN})
    {
        CHECK(curve.Evaluate(time) == 7.0f);
    }
    REQUIRE(curve.AddKey({.m_time = 4.0f, .m_value = 9.0f}));
    CHECK(curve.Evaluate(kNaN) == 7.0f);
    CHECK(curve.Evaluate(kInfinity) == 9.0f);
}

TEST_CASE("ParameterCurve: editing keys")
{
    ParameterCurve<float> curve = MakeCurve({{.m_time = 2.0f, .m_value = 2.0f}, {.m_time = 1.0f, .m_value = 1.0f}});
    CHECK(curve.GetStartTime() == 1.0f);
    CHECK(curve.GetEndTime() == 2.0f);

    CHECK_FALSE(curve.SetKeys({{.m_time = 0.0f}, {.m_time = -0.0f}}));
    CHECK_FALSE(curve.SetKeys({{.m_time = kNaN}, {.m_time = 1.0f}}));
    CHECK_FALSE(curve.SetKeys({{.m_time = 0.0f, .m_value = kInfinity}}));
    CHECK_FALSE(curve.SetKeys({{.m_time = 0.0f, .m_arriveTangent = kNaN}}));
    CHECK_FALSE(curve.SetKeys({{.m_time = 0.0f, .m_interpolation = static_cast<CurveInterpolation>(9)}}));
    CHECK_FALSE(curve.AddKey({.m_time = 0.0f, .m_leaveTangent = kNaN}));
    CHECK(curve.GetKeys().size() == 2);

    REQUIRE(curve.AddKey({.m_time = 1.5f, .m_value = 5.0f}));
    REQUIRE(curve.AddKey({.m_time = 2.0f, .m_value = 8.0f}));
    REQUIRE(curve.GetKeys().size() == 3);
    CHECK(curve.Evaluate(1.5f) == 5.0f);
    CHECK(curve.Evaluate(2.0f) == 8.0f);
    curve.RemoveKey(1);
    CHECK(curve.GetKeys().size() == 2);
}

TEST_CASE("ParameterCurve: the three interpolations, exact at the keys")
{
    const ParameterCurve<float> curve = MakeCurve({
        {.m_time = 0.0f, .m_value = 0.1f, .m_interpolation = CurveInterpolation::Constant},
        {.m_time = 1.0f, .m_value = 0.7f, .m_interpolation = CurveInterpolation::Linear},
        {.m_time = 3.0f, .m_value = 1.3f, .m_leaveTangent = 1.0f, .m_interpolation = CurveInterpolation::Cubic},
        {.m_time = 5.0f, .m_value = -2.9f, .m_arriveTangent = -1.0f},
    });
    for (const Key& key : curve.GetKeys())
    {
        CHECK(curve.Evaluate(key.m_time) == key.m_value);
    }
    CHECK(curve.Evaluate(0.999f) == 0.1f);
    CHECK(curve.Evaluate(1.5f) == doctest::Approx(0.85f));
    // Hermite at the middle: (p0 + p1) / 2 + duration * (m0 - m1) / 8.
    CHECK(curve.Evaluate(4.0f) == doctest::Approx((1.3f - 2.9f) / 2.0f + 2.0f * 2.0f / 8.0f));
    CHECK((curve.Evaluate(3.001f) - 1.3f) / 0.001f == doctest::Approx(1.0f).epsilon(0.01));
    CHECK((-2.9f - curve.Evaluate(4.999f)) / 0.001f == doctest::Approx(-1.0f).epsilon(0.01));
}

TEST_CASE("ParameterCurve: extrapolations")
{
    ParameterCurve<float> curve = MakeCurve({{.m_time = 1.0f, .m_value = 10.0f}, {.m_time = 3.0f, .m_value = 30.0f}});
    CHECK(curve.Evaluate(0.0f) == 10.0f);
    CHECK(curve.Evaluate(9.0f) == 30.0f);

    curve.SetExtrapolation(CurveExtrapolation::Repeat, CurveExtrapolation::Repeat);
    CHECK(curve.Evaluate(3.0f) == 30.0f);
    CHECK(curve.Evaluate(3.5f) == doctest::Approx(15.0f));
    CHECK(curve.Evaluate(5.0f) == 10.0f);
    CHECK(curve.Evaluate(0.5f) == doctest::Approx(25.0f));

    curve.SetExtrapolation(CurveExtrapolation::Mirror, CurveExtrapolation::Mirror);
    CHECK(curve.Evaluate(3.5f) == doctest::Approx(25.0f));
    CHECK(curve.Evaluate(5.0f) == 10.0f);
    CHECK(curve.Evaluate(7.0f) == 30.0f);
    CHECK(curve.Evaluate(0.5f) == doctest::Approx(15.0f));

    curve.SetExtrapolation(static_cast<CurveExtrapolation>(200), static_cast<CurveExtrapolation>(200));
    CHECK(curve.Evaluate(0.0f) == 10.0f);
    CHECK(curve.Evaluate(9.0f) == 30.0f);
}

TEST_CASE("ParameterCurve: vectors, and evaluation never allocates")
{
    ParameterCurve<glm::vec3> curve;
    REQUIRE(curve.SetKeys({{.m_time = 0.0f, .m_value = glm::vec3(0.0f, 1.0f, 2.0f),
                            .m_interpolation = CurveInterpolation::Cubic},
                           {.m_time = 1.0f, .m_value = glm::vec3(4.0f, 3.0f, 2.0f)}}));
    const std::size_t before = AllocationCounter::GetCount();
    const glm::vec3 middle = curve.Evaluate(0.5f);
    const std::size_t after = AllocationCounter::GetCount();
    CHECK(after == before);
    CHECK(middle == glm::vec3(2.0f));
}

TEST_CASE("CurveTangents: smooth ones are those of a parabola")
{
    std::vector<Key> keys;
    for (const float time : {0.0f, 1.0f, 3.0f, 4.0f})
    {
        keys.push_back({.m_time = time, .m_value = time * time});
    }
    CurveTangents<float>::ComputeSmooth(keys);
    CHECK(keys[1].m_leaveTangent == doctest::Approx(2.0f));
    CHECK(keys[1].m_arriveTangent == keys[1].m_leaveTangent);
    CHECK(keys[2].m_leaveTangent == doctest::Approx(6.0f));
    CHECK(keys[0].m_leaveTangent == 1.0f);
    CHECK(keys[3].m_arriveTangent == 7.0f);
    CHECK(keys[0].m_interpolation == CurveInterpolation::Linear);

    std::vector<Key> one = {{.m_leaveTangent = 3.0f}};
    CurveTangents<float>::ComputeSmooth(one);
    CHECK(one[0].m_leaveTangent == 0.0f);
    CurveTangents<float>::ComputeSmooth({});
    CurveTangents<float>::ComputeMonotone({});
}

TEST_CASE("CurveTangents: monotone ones never overshoot")
{
    std::vector<CurveKey<glm::vec2>> keys;
    const std::vector<std::pair<float, glm::vec2>> data = {
        {0.0f, {0.0f, 1.0f}}, {0.1f, {0.001f, 0.0f}}, {1.0f, {1.0f, 0.0f}},  {1.05f, {1.0f, 1.0f}},
        {4.0f, {1.0f, 0.2f}}, {4.1f, {9.0f, 0.9f}},   {10.0f, {9.1f, 0.1f}},
    };
    for (const auto& [time, value] : data)
    {
        keys.push_back({.m_time = time, .m_value = value, .m_interpolation = CurveInterpolation::Cubic});
    }
    CurveTangents<glm::vec2>::ComputeMonotone(keys);
    ParameterCurve<glm::vec2> curve;
    REQUIRE(curve.SetKeys(keys));

    for (std::size_t i = 0; i + 1 < keys.size(); ++i)
    {
        const glm::vec2 low = glm::min(keys[i].m_value, keys[i + 1].m_value);
        const glm::vec2 high = glm::max(keys[i].m_value, keys[i + 1].m_value);
        glm::vec2 previous = keys[i].m_value;
        for (int s = 0; s <= 2000; ++s)
        {
            const float time = keys[i].m_time + (keys[i + 1].m_time - keys[i].m_time) * static_cast<float>(s) / 2000.0f;
            const glm::vec2 value = curve.Evaluate(time);
            for (int c = 0; c < 2; ++c)
            {
                CHECK(value[c] >= low[c]);
                CHECK(value[c] <= high[c]);
                // And monotone inside the segment.
                const float direction = keys[i + 1].m_value[c] - keys[i].m_value[c];
                CHECK((value[c] - previous[c]) * direction >= -1e-6f);
            }
            previous = value;
        }
    }
}

TEST_CASE("ColorGradient: defaults and limits")
{
    ColorGradient gradient;
    CHECK(gradient.Evaluate(0.0f) == glm::vec4(1.0f));
    REQUIRE(gradient.m_opacity.SetKeys({{.m_time = 2.0f, .m_value = -1.0f}, {.m_time = 3.0f, .m_value = 4.0f}}));
    CHECK(gradient.GetStartTime() == 2.0f);
    CHECK(gradient.GetEndTime() == 3.0f);
    CHECK(gradient.Evaluate(2.0f) == glm::vec4(1.0f, 1.0f, 1.0f, 0.0f));
    CHECK(gradient.Evaluate(3.0f).a == 1.0f);

    REQUIRE(gradient.m_color.SetKeys({{.m_time = 0.0f, .m_value = glm::vec3(-1.0f, 5.0f, 0.5f)}}));
    CHECK(gradient.GetStartTime() == 0.0f);
    CHECK(glm::vec3(gradient.Evaluate(1.0f)) == glm::vec3(0.0f, 5.0f, 0.5f));
    CHECK(gradient.IsValid());
}

TEST_CASE("CurveParamTypes: round trip of a gradient, and a corrupt curve")
{
    TypeRegistry registry;
    CurveParamTypes::Register(registry);
    registry.Freeze();
    CHECK(registry.FindByName("CurveKeyVec2") != nullptr);
    CHECK(registry.FindByName("CurveVec4") != nullptr);
    const ArchiveSerializer serializer(registry);

    ColorGradient gradient;
    REQUIRE(gradient.m_color.SetKeys(
        {{.m_time = 0.0f, .m_value = glm::vec3(2.0f, 0.0f, 0.0f), .m_interpolation = CurveInterpolation::Cubic},
         {.m_time = 1.0f, .m_value = glm::vec3(0.0f, 1.0f, 0.0f), .m_arriveTangent = glm::vec3(1.0f, 2.0f, 3.0f)}}));
    REQUIRE(gradient.m_opacity.SetKeys({{.m_time = 0.5f, .m_value = 0.25f}}));
    gradient.m_color.SetExtrapolation(CurveExtrapolation::Mirror, CurveExtrapolation::Repeat);

    const auto archive = serializer.Write(gradient);
    REQUIRE(archive);
    ColorGradient loaded;
    REQUIRE(serializer.Read(*archive, loaded) == ArchiveReadResult::Success);
    CHECK(loaded.IsValid());
    CHECK(loaded.m_color.GetExtrapolationBefore() == CurveExtrapolation::Mirror);
    CHECK(loaded.m_color.GetExtrapolationAfter() == CurveExtrapolation::Repeat);
    CHECK(serializer.Write(loaded) == archive);
    for (const float time : {-0.7f, 0.0f, 0.3f, 1.0f, 2.2f})
    {
        CHECK(loaded.Evaluate(time) == gradient.Evaluate(time));
    }

    // Keys that no editor would write: unsorted, repeated, not finite and of unknown kinds.
    std::vector<Key> keys = {{.m_time = 5.0f, .m_value = 1.0f},
                             {.m_time = kNaN, .m_value = 2.0f},
                             {.m_time = 1.0f, .m_value = kNaN, .m_interpolation = static_cast<CurveInterpolation>(77)},
                             {.m_time = 1.0f, .m_value = 4.0f},
                             {.m_time = -kInfinity, .m_value = 5.0f}};
    // Written through reflection, which does not check them, as when loading a file.
    const TypeInfo* const type = registry.Find<ParameterCurve<float>>();
    ParameterCurve<float> corrupt;
    *static_cast<std::vector<Key>*>(type->m_properties[0].GetPointer(&corrupt)) = keys;
    corrupt.SetExtrapolation(static_cast<CurveExtrapolation>(99), CurveExtrapolation::Repeat);
    const auto bytes = serializer.Write(corrupt);
    REQUIRE(bytes);
    ParameterCurve<float> read;
    REQUIRE(serializer.Read(*bytes, read) == ArchiveReadResult::Success);
    CHECK_FALSE(read.IsValid());
    for (const float time : {-kInfinity, -1.0f, 1.0f, 3.0f, 5.0f, 7.0f, kInfinity, kNaN})
    {
        static_cast<void>(read.Evaluate(time)); // Only that it stays inside the keys.
    }
}
