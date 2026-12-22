#include <RealityCore/Curves/CubicBezier.h>

#include <doctest/doctest.h>

#include <array>
#include <cmath>

using namespace reality::core;

namespace
{

double Cube(double t)
{
    return 2.0 * t * t * t - 4.0 * t * t + 3.0 * t - 5.0;
}

// Bezier form of the cubic above.
const CubicBezier<double> kPolynomial = CubicBezier<double>::FromHermite(Cube(0.0), 3.0, Cube(1.0), 1.0);

} // namespace

TEST_CASE("CubicBezier: a known polynomial and its derivatives")
{
    for (int i = -4; i <= 12; ++i)
    {
        const double t = i / 8.0;
        CHECK(kPolynomial.Evaluate(t) == doctest::Approx(Cube(t)));
        CHECK(kPolynomial.EvaluateDerivative(t) == doctest::Approx(6.0 * t * t - 8.0 * t + 3.0));
        CHECK(kPolynomial.EvaluateSecondDerivative(t) == doctest::Approx(12.0 * t - 8.0));
    }
}

TEST_CASE("CubicBezier: ends are exact")
{
    const CubicBezier<glm::vec3> curve{{glm::vec3(0.1f, 0.2f, 0.3f), glm::vec3(1.7f, -3.1f, 0.0f),
                                        glm::vec3(-2.3f, 5.9f, 1.0f), glm::vec3(0.7f, 0.11f, -9.3f)}};
    CHECK(curve.Evaluate(0.0f) == curve.m_points[0]);
    CHECK(curve.Evaluate(1.0f) == curve.m_points[3]);
}

TEST_CASE("CubicBezier: lines and quadratics convert exactly")
{
    const auto line = CubicBezier<glm::dvec3>::FromLine(glm::dvec3(1.0, 2.0, 3.0), glm::dvec3(5.0, -2.0, 7.0));
    const auto quadratic = CubicBezier<glm::dvec3>::FromQuadratic(glm::dvec3(0.0), glm::dvec3(1.0, 2.0, 0.0),
                                                                  glm::dvec3(2.0, 0.0, 0.0));
    for (int i = 0; i <= 10; ++i)
    {
        const double t = i / 10.0;
        CHECK(glm::distance(line.Evaluate(t), glm::dvec3(1.0 + 4.0 * t, 2.0 - 4.0 * t, 3.0 + 4.0 * t)) < 1e-14);
        const glm::dvec3 parabola(2.0 * t, 4.0 * t * (1.0 - t), 0.0);
        CHECK(glm::distance(quadratic.Evaluate(t), parabola) < 1e-14);
    }
}

TEST_CASE("CubicBezier: derivatives match finite differences")
{
    const CubicBezier<glm::dvec3> curve{{glm::dvec3(0.0), glm::dvec3(1.0, 3.0, -1.0), glm::dvec3(4.0, -2.0, 2.0),
                                         glm::dvec3(5.0, 1.0, 0.5)}};
    constexpr double kStep = 1e-5;
    for (int i = 1; i < 10; ++i)
    {
        const double t = i / 10.0;
        const glm::dvec3 first = (curve.Evaluate(t + kStep) - curve.Evaluate(t - kStep)) / (2.0 * kStep);
        const glm::dvec3 second =
            (curve.EvaluateDerivative(t + kStep) - curve.EvaluateDerivative(t - kStep)) / (2.0 * kStep);
        CHECK(glm::distance(curve.EvaluateDerivative(t), first) < 1e-7);
        CHECK(glm::distance(curve.EvaluateSecondDerivative(t), second) < 1e-7);
    }
}

TEST_CASE("CubicBezier: splitting keeps the shape and shares the middle point")
{
    const CubicBezier<glm::vec2> curve{
        {glm::vec2(0.0f), glm::vec2(1.0f, 3.0f), glm::vec2(4.0f, -2.0f), glm::vec2(5.0f, 1.0f)}};
    const auto [first, second] = curve.Split(0.3f);
    CHECK(first.m_points[0] == curve.m_points[0]);
    CHECK(second.m_points[3] == curve.m_points[3]);
    CHECK(first.m_points[3] == second.m_points[0]);
    for (int i = 0; i <= 8; ++i)
    {
        const float t = static_cast<float>(i) / 8.0f;
        CHECK(glm::distance(first.Evaluate(t), curve.Evaluate(0.3f * t)) < 1e-5f);
        CHECK(glm::distance(second.Evaluate(t), curve.Evaluate(0.3f + 0.7f * t)) < 1e-5f);
    }
}

TEST_CASE("CubicBezier: Catmull-Rom with coincident points")
{
    const glm::dvec3 a(0.0);
    const glm::dvec3 b(1.0, 0.0, 0.0);
    const glm::dvec3 c(2.0, 1.0, 0.0);
    for (const double alpha : {0.0, 0.5, 1.0, 0.75})
    {
        CAPTURE(alpha);
        for (const auto& points : {std::array{a, a, b, c}, std::array{a, b, c, c}, std::array{a, a, b, b}})
        {
            const auto curve =
                CubicBezier<glm::dvec3>::FromCatmullRom(points[0], points[1], points[2], points[3], alpha);
            CHECK(curve.Evaluate(0.0) == points[1]);
            CHECK(curve.Evaluate(1.0) == points[2]);
            CHECK(glm::all(glm::equal(curve.Evaluate(0.5), curve.Evaluate(0.5)))); // Not NaN.
        }
    }
    // An empty segment is the point, unless the spline is uniform.
    const auto point = CubicBezier<glm::dvec3>::FromCatmullRom(a, b, b, c, 0.5);
    CHECK(point.Evaluate(0.37) == b);
}

TEST_CASE("CubicBezier: a uniform Catmull-Rom has the classic tangents")
{
    const auto curve = CubicBezier<double>::FromCatmullRom(0.0, 1.0, 4.0, 9.0, 0.0);
    CHECK(curve.EvaluateDerivative(0.0) == doctest::Approx(2.0));
    CHECK(curve.EvaluateDerivative(1.0) == doctest::Approx(4.0));
}

TEST_CASE("CubicBezier: B-spline basis")
{
    const auto curve = CubicBezier<double>::FromBSpline(1.0, 2.0, 7.0, 3.0);
    CHECK(curve.Evaluate(0.0) == doctest::Approx((1.0 + 4.0 * 2.0 + 7.0) / 6.0));
    CHECK(curve.Evaluate(1.0) == doctest::Approx((2.0 + 4.0 * 7.0 + 3.0) / 6.0));
    CHECK(curve.EvaluateDerivative(0.0) == doctest::Approx(3.0));
    CHECK(CubicBezier<double>::FromBSpline(0.3, 0.3, 0.3, 0.3).Evaluate(0.7) == 0.3);
}
