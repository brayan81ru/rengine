#include <RealityCore/Curves/ArcLengthSpline.h>
#include <RealityCore/Curves/Spline.h>
#include <RealityCore/Curves/SplineSampler.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

using namespace reality::core;

namespace
{

// An S shape, with an inflection in the middle of the segment, and a segment whose controls leave its chord.
const std::vector<glm::dvec3> kShape = {glm::dvec3(0.0),           glm::dvec3(3.0, 4.0, 0.0),
                                        glm::dvec3(1.0, -4.0, 0.0), glm::dvec3(4.0, 0.0, 0.0),
                                        glm::dvec3(9.0, 0.0, 0.0),  glm::dvec3(-1.0, 0.0, 0.0),
                                        glm::dvec3(4.0, 1.0, 0.0)};

double DistanceToPolyline(const glm::dvec3& point, const std::vector<glm::dvec3>& line)
{
    double best = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i + 1 < line.size(); ++i)
    {
        const glm::dvec3 chord = line[i + 1] - line[i];
        const double squared = glm::dot(chord, chord);
        const double t = squared > 0.0 ? std::clamp(glm::dot(point - line[i], chord) / squared, 0.0, 1.0) : 0.0;
        best = std::min(best, glm::distance(point, line[i] + chord * t));
    }
    return best;
}

} // namespace

TEST_CASE("SplineSampler: flattening stays within the error")
{
    const auto spline = *Spline<glm::dvec3>::FromBezier(kShape);
    std::size_t previous = 0;
    for (const double maxError : {0.5, 0.05, 0.001})
    {
        CAPTURE(maxError);
        const std::vector<glm::dvec3> points = SplineSampler<glm::dvec3>::Flatten(spline, maxError);
        CHECK(points.front() == kShape.front());
        CHECK(points.back() == kShape.back());
        CHECK(points.size() > previous);
        previous = points.size();
        double worst = 0.0;
        for (int i = 0; i <= 4000; ++i)
        {
            worst = std::max(worst, DistanceToPolyline(spline.Evaluate(i * spline.GetMaxParameter() / 4000.0), points));
        }
        CHECK(worst <= maxError);
    }
}

TEST_CASE("SplineSampler: straight, closed and limited")
{
    const std::vector<glm::vec2> square = {glm::vec2(0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f, 1.0f)};
    const auto closed = *Spline<glm::vec2>::FromPolyline(square, true);
    const auto points = SplineSampler<glm::vec2>::Flatten(closed, 0.01);
    CHECK(points.size() == 4);
    CHECK(points.front() == points.back());

    const auto curved = *Spline<glm::dvec3>::FromBezier(std::span(kShape).first(4));
    CHECK(SplineSampler<glm::dvec3>::Flatten(curved, 1e-30).size() == 1025);

    const ScopedAssertRecorder asserts;
    CHECK(SplineSampler<glm::vec2>::Flatten(closed, 0.0).empty());
    CHECK(SplineSampler<glm::vec2>::Flatten(closed, std::numeric_limits<double>::quiet_NaN()).empty());
    CHECK(SplineSampler<glm::vec2>::SampleEvenly(ArcLengthSpline<glm::vec2>(closed), 1).empty());
#if !REALITY_SHIPPING
    CHECK(asserts.GetCount() == 3);
#endif
}

TEST_CASE("SplineSampler: even samples")
{
    const ArcLengthSpline<glm::dvec3> open(*Spline<glm::dvec3>::FromBezier(kShape), 1e-10);
    const auto points = SplineSampler<glm::dvec3>::SampleEvenly(open, 17);
    REQUIRE(points.size() == 17);
    CHECK(points.front() == kShape.front());
    CHECK(points.back() == kShape.back());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const double distance = open.GetLength() * static_cast<double>(i) / 16.0;
        CHECK(glm::distance(points[i], open.EvaluateAtDistance(distance)) < 1e-12);
    }

    const std::vector<glm::dvec3> square = {glm::dvec3(0.0), glm::dvec3(1.0, 0.0, 0.0), glm::dvec3(1.0, 1.0, 0.0),
                                            glm::dvec3(0.0, 1.0, 0.0)};
    const ArcLengthSpline<glm::dvec3> closed(*Spline<glm::dvec3>::FromPolyline(square, true));
    const auto around = SplineSampler<glm::dvec3>::SampleEvenly(closed, 8);
    REQUIRE(around.size() == 8);
    for (std::size_t i = 0; i < around.size(); ++i)
    {
        CHECK(glm::distance(around[i], around[(i + 1) % around.size()]) == doctest::Approx(0.5));
    }
}
