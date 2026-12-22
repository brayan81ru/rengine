#include <RealityCore/Curves/Spline.h>

#include <doctest/doctest.h>

#include <array>
#include <limits>
#include <span>
#include <vector>

using namespace reality::core;

namespace
{

const std::vector<glm::dvec3> kPoints = {glm::dvec3(0.0), glm::dvec3(1.0, 2.0, 0.0), glm::dvec3(4.0, 1.0, 1.0),
                                         glm::dvec3(5.0, -2.0, 0.0), glm::dvec3(2.0, -3.0, -1.0)};

// Position, and derivative if asked, are the same on both sides of every joint.
void CheckContinuity(const Spline<glm::dvec3>& spline, bool hasSmoothTangent)
{
    constexpr double kStep = 1e-9;
    const int joints = static_cast<int>(spline.GetMaxParameter());
    for (int i = spline.IsClosed() ? 0 : 1; i < joints; ++i)
    {
        CAPTURE(i);
        CHECK(glm::distance(spline.Evaluate(i - kStep), spline.Evaluate(i + kStep)) < 1e-6);
        if (hasSmoothTangent)
        {
            CHECK(glm::distance(spline.EvaluateDerivative(i - kStep), spline.EvaluateDerivative(i + kStep)) < 1e-6);
        }
    }
}

} // namespace

TEST_CASE("Spline: factories reject too few or non finite points")
{
    const std::vector<float> one = {1.0f};
    const std::vector<float> two = {1.0f, 2.0f};
    const std::vector<float> three = {1.0f, 2.0f, 3.0f};
    const std::vector<float> bad = {1.0f, std::numeric_limits<float>::quiet_NaN(), 3.0f, 4.0f};
    CHECK_FALSE(Spline<float>::FromPolyline(one));
    CHECK_FALSE(Spline<float>::FromPolyline(two, true));
    CHECK(Spline<float>::FromPolyline(three, true));
    CHECK_FALSE(Spline<float>::FromPolyline(bad));
    CHECK_FALSE(Spline<float>::FromBezier(three));
    CHECK_FALSE(Spline<float>::FromHermite(two, three));
    CHECK_FALSE(Spline<float>::FromHermite(one, one));
    CHECK_FALSE(Spline<float>::FromCatmullRom(two, 0.5, true));
    CHECK_FALSE(Spline<float>::FromCatmullRom(bad));
    CHECK_FALSE(Spline<float>::FromCatmullRom(three, std::numeric_limits<double>::infinity()));
    CHECK_FALSE(Spline<float>::FromBSpline(three));
    CHECK(Spline<float>::FromBSpline(three, true)->GetSegments().size() == 3);
    CHECK_FALSE(Spline<float>::FromBSpline(two, true));
}

TEST_CASE("Spline: interpolating kinds pass through their points")
{
    const std::vector<glm::dvec3> tangents(kPoints.size(), glm::dvec3(1.0, 0.0, 0.0));
    for (const bool isClosed : {false, true})
    {
        CAPTURE(isClosed);
        const auto splines = std::array{*Spline<glm::dvec3>::FromPolyline(kPoints, isClosed),
                                        *Spline<glm::dvec3>::FromHermite(kPoints, tangents, isClosed),
                                        *Spline<glm::dvec3>::FromCatmullRom(kPoints, 0.5, isClosed)};
        for (const Spline<glm::dvec3>& spline : splines)
        {
            CHECK(spline.GetSegments().size() == kPoints.size() - (isClosed ? 0 : 1));
            for (std::size_t i = 0; i < kPoints.size(); ++i)
            {
                CHECK(spline.Evaluate(static_cast<double>(i)) == kPoints[i]);
            }
        }
        CheckContinuity(splines[0], false);
        CheckContinuity(splines[1], true);
        CheckContinuity(splines[2], false);
    }
}

TEST_CASE("Spline: uniform Catmull-Rom and B-spline have continuous tangents")
{
    for (const bool isClosed : {false, true})
    {
        CheckContinuity(*Spline<glm::dvec3>::FromCatmullRom(kPoints, 0.0, isClosed), true);
        const auto bSpline = *Spline<glm::dvec3>::FromBSpline(kPoints, isClosed);
        CheckContinuity(bSpline, true);
        const auto segments = bSpline.GetSegments();
        for (std::size_t i = 0; i + 1 < segments.size(); ++i)
        {
            CHECK(segments[i].m_points[3] == segments[i + 1].m_points[0]);
            CHECK(glm::distance(segments[i].EvaluateSecondDerivative(1.0),
                                segments[i + 1].EvaluateSecondDerivative(0.0))
                  < 1e-12);
        }
    }
}

TEST_CASE("Spline: parameter outside the range, closed curves and NaN")
{
    const auto open = *Spline<glm::dvec3>::FromCatmullRom(kPoints);
    const auto closed = *Spline<glm::dvec3>::FromCatmullRom(kPoints, 0.5, true);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();

    CHECK(open.Evaluate(-3.0) == kPoints.front());
    CHECK(open.Evaluate(99.0) == kPoints.back());
    CHECK(open.Evaluate(infinity) == kPoints.back());
    CHECK(open.Evaluate(-infinity) == kPoints.front());
    CHECK(open.Evaluate(nan) == kPoints.front());

    const double count = closed.GetMaxParameter();
    CHECK(closed.Evaluate(count) == closed.Evaluate(0.0));
    CHECK(closed.Evaluate(count + 1.25) == closed.Evaluate(1.25));
    CHECK(closed.Evaluate(-0.75) == closed.Evaluate(count - 0.75));
    CHECK(closed.Evaluate(-1e-300) == kPoints.front());
    CHECK(closed.Evaluate(nan) == kPoints.front());
    CHECK(closed.Evaluate(infinity) == kPoints.front());
}

TEST_CASE("Spline: Bezier chains, closed if they end where they start")
{
    const std::vector<glm::vec2> points = {glm::vec2(0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(2.0f, 1.0f),
                                           glm::vec2(3.0f, 0.0f), glm::vec2(2.0f, -1.0f), glm::vec2(1.0f, -1.0f),
                                           glm::vec2(0.0f)};
    const auto spline = *Spline<glm::vec2>::FromBezier(points);
    CHECK(spline.IsClosed());
    CHECK(spline.GetSegments().size() == 2);
    CHECK(spline.Evaluate(1.0) == points[3]);
    CHECK_FALSE(Spline<glm::vec2>::FromBezier(std::span(points).first(4))->IsClosed());
    CHECK_FALSE(Spline<glm::vec2>::FromBezier(std::span(points).first(6)));
}
