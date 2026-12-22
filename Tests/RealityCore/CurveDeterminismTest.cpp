#include <RealityCore/CurveParams/CurveLut.h>
#include <RealityCore/CurveParams/CurveTangents.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/Curves/ArcLengthSpline.h>
#include <RealityCore/Curves/SplineSampler.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Tween/EasingFunctions.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <span>
#include <vector>

using namespace reality::core;

// The same numbers in Windows, Linux and macOS: the cooker stores them.

namespace
{

template <class T>
std::uint64_t HashOf(std::span<const T> values)
{
    return Fnv1a64::Hash(std::as_bytes(values));
}

} // namespace

TEST_CASE("Curves: texels of a table have the same bits everywhere")
{
    std::vector<CurveKey<glm::vec3>> keys;
    for (int i = 0; i < 7; ++i)
    {
        const float t = static_cast<float>(i) * 0.37f;
        keys.push_back({.m_time = t,
                        .m_value = glm::vec3(t * 1.7f - t * t, 1.0f / (t + 0.3f), static_cast<float>(i % 3)),
                        .m_interpolation = CurveInterpolation::Cubic});
    }
    CurveTangents<glm::vec3>::ComputeMonotone(keys);
    ParameterCurve<glm::vec3> curve;
    REQUIRE(curve.SetKeys(keys));
    const CurveLut lut = CurveLut::Bake(curve, {.m_maxTexels = 512, .m_maxError = 0.001f});
    CHECK(lut.GetInfo().m_texelCount == 256);
    CHECK(HashOf(lut.GetTexels()) == 1868058352590372350ULL);
}

TEST_CASE("Curves: splines and their lengths have the same bits everywhere")
{
    const std::vector<glm::dvec3> points = {glm::dvec3(0.1, 0.2, 0.3), glm::dvec3(1.7, 2.9, -0.4),
                                            glm::dvec3(4.3, 1.1, 1.9), glm::dvec3(5.5, -2.7, 0.6),
                                            glm::dvec3(2.2, -3.3, -1.1)};
    std::vector<double> numbers;
    const auto add = [&numbers](const glm::dvec3& value)
    { numbers.insert(numbers.end(), {value.x, value.y, value.z}); };
    for (const auto& spline : {*Spline<glm::dvec3>::FromCatmullRom(points, 0.5, true),
                               *Spline<glm::dvec3>::FromBSpline(points)})
    {
        const ArcLengthSpline<glm::dvec3> measured(spline);
        numbers.push_back(measured.GetLength());
        for (int i = 0; i <= 100; ++i)
        {
            add(spline.Evaluate(i * 0.047));
            add(spline.EvaluateDerivative(i * 0.047));
            numbers.push_back(measured.ToDistance(i * 0.047));
            numbers.push_back(measured.ToParameter(i * 0.131));
        }
        for (const glm::dvec3& point : SplineSampler<glm::dvec3>::Flatten(spline, 0.01))
        {
            add(point);
        }
    }
    CHECK(HashOf(std::span<const double>(numbers)) == 5339314036001440767ULL);
}

TEST_CASE("Curves: the easings without trigonometry or powers have the same bits everywhere")
{
    std::vector<double> numbers;
    for (int i = 0; i <= 30; ++i)
    {
        const auto easing = static_cast<Easing>(i);
        const bool isPortable = (i < 13 || i > 18) && !(i >= 25 && i <= 27);
        for (int step = 0; isPortable && step <= 97; ++step)
        {
            numbers.push_back(EasingFunctions::Evaluate(easing, step / 97.0));
        }
    }
    CHECK(HashOf(std::span<const double>(numbers)) == 17137082210416837188ULL);
}
