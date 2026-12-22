#include <RealityCore/Curves/ArcLengthSpline.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace reality::core;

namespace
{

// y = x * x for x in [0, 1].
ArcLengthSpline<glm::dvec3> Parabola(double tolerance)
{
    const std::vector<glm::dvec3> points = {glm::dvec3(0.0), glm::dvec3(1.0 / 3.0, 0.0, 0.0),
                                            glm::dvec3(2.0 / 3.0, 1.0 / 3.0, 0.0), glm::dvec3(1.0, 1.0, 0.0)};
    return ArcLengthSpline<glm::dvec3>(*Spline<glm::dvec3>::FromBezier(points), tolerance);
}

double ParabolaLength(double x)
{
    return 0.5 * x * std::sqrt(1.0 + 4.0 * x * x) + 0.25 * std::asinh(2.0 * x);
}

void CheckRoundTrip(const ArcLengthSpline<glm::dvec3>& curve)
{
    const double length = curve.GetLength();
    double previousParameter = 0.0;
    for (int i = 0; i <= 1000; ++i)
    {
        // Short of the end, which wraps to the start in a closed curve.
        const double distance = length * i / 1001.0;
        const double u = curve.ToParameter(distance);
        CHECK(curve.ToDistance(u) == doctest::Approx(distance).epsilon(1e-9));
        CHECK(u >= previousParameter);
        previousParameter = u;
    }
}

} // namespace

TEST_CASE("ArcLengthSpline: length of a line and of a parabola")
{
    const std::vector<glm::vec3> line = {glm::vec3(1.0f, 1.0f, 1.0f), glm::vec3(3.0f, 4.0f, 7.0f)};
    const ArcLengthSpline<glm::vec3> straight(*Spline<glm::vec3>::FromPolyline(line));
    CHECK(straight.GetLength() == doctest::Approx(7.0).epsilon(1e-6));
    CHECK(straight.ToDistance(0.25) == doctest::Approx(1.75).epsilon(1e-6));
    CHECK(straight.ToParameter(3.5) == doctest::Approx(0.5).epsilon(1e-6));

    const auto parabola = Parabola(1e-10);
    CHECK(parabola.GetLength() == doctest::Approx(ParabolaLength(1.0)).epsilon(1e-10));
    for (int i = 1; i < 20; ++i)
    {
        const double x = i / 20.0; // The parameter is x.
        CHECK(parabola.ToDistance(x) == doctest::Approx(ParabolaLength(x)).epsilon(1e-9));
        CHECK(parabola.ToParameter(ParabolaLength(x)) == doctest::Approx(x).epsilon(1e-9));
        CHECK(glm::distance(parabola.EvaluateAtDistance(ParabolaLength(x)), glm::dvec3(x, x * x, 0.0)) < 1e-8);
    }
}

TEST_CASE("ArcLengthSpline: ends are exact, open curves clamp and closed ones wrap")
{
    const auto curve = Parabola(1e-6);
    CHECK(curve.ToDistance(0.0) == 0.0);
    CHECK(curve.ToDistance(1.0) == curve.GetLength());
    CHECK(curve.ToParameter(0.0) == 0.0);
    CHECK(curve.ToParameter(curve.GetLength()) == 1.0);
    CHECK(curve.ToDistance(-1.0) == 0.0);
    CHECK(curve.ToDistance(5.0) == curve.GetLength());
    CHECK(curve.ToParameter(-1.0) == 0.0);
    CHECK(curve.ToParameter(1e9) == 1.0);
    CHECK(curve.ToDistance(std::numeric_limits<double>::quiet_NaN()) == 0.0);
    CHECK(curve.ToParameter(std::numeric_limits<double>::quiet_NaN()) == 0.0);

    const std::vector<glm::dvec3> square = {glm::dvec3(0.0), glm::dvec3(1.0, 0.0, 0.0), glm::dvec3(1.0, 1.0, 0.0),
                                            glm::dvec3(0.0, 1.0, 0.0)};
    const ArcLengthSpline<glm::dvec3> closed(*Spline<glm::dvec3>::FromPolyline(square, true));
    CHECK(closed.GetLength() == doctest::Approx(4.0));
    CHECK(closed.ToDistance(5.0) == doctest::Approx(1.0));
    CHECK(closed.ToDistance(-1.0) == doctest::Approx(3.0));
    CHECK(closed.ToParameter(5.5) == doctest::Approx(1.5));
    CHECK(closed.ToParameter(-0.5) == doctest::Approx(3.5));
    CHECK(closed.ToParameter(closed.GetLength()) == 0.0);
}

TEST_CASE("ArcLengthSpline: distance and parameter are inverse and increasing")
{
    CheckRoundTrip(Parabola(1e-6));

    const std::vector<glm::dvec3> points = {glm::dvec3(0.0), glm::dvec3(1.0, 5.0, 0.0), glm::dvec3(1.0, 5.0, 0.0),
                                            glm::dvec3(9.0, 4.0, 1.0), glm::dvec3(9.5, 4.0, 1.0)};
    CheckRoundTrip(ArcLengthSpline<glm::dvec3>(*Spline<glm::dvec3>::FromCatmullRom(points)));
    CheckRoundTrip(ArcLengthSpline<glm::dvec3>(*Spline<glm::dvec3>::FromCatmullRom(points, 0.0, true)));
    CheckRoundTrip(ArcLengthSpline<glm::dvec3>(*Spline<glm::dvec3>::FromPolyline(points)));
}

TEST_CASE("ArcLengthSpline: a cusp where the speed is zero")
{
    // Goes forwards to 4.5 / 8 and back: x = 3t(1-t)^2 + 3t^2(1-t) has its maximum at the middle.
    const std::vector<glm::dvec3> points = {glm::dvec3(0.0), glm::dvec3(1.0, 0.0, 0.0), glm::dvec3(1.0, 0.0, 0.0),
                                            glm::dvec3(0.0)};
    const ArcLengthSpline<glm::dvec3> curve(*Spline<glm::dvec3>::FromBezier(points), 1e-9);
    CHECK(curve.GetLength() == doctest::Approx(1.5).epsilon(1e-9));
    CHECK(curve.ToDistance(0.5) == doctest::Approx(0.75).epsilon(1e-9));
    CHECK(curve.ToParameter(0.75) == doctest::Approx(0.5).epsilon(1e-4));
    double previous = 0.0;
    for (int i = 0; i < 2000; ++i) // It is closed: the end wraps to the start.
    {
        const double distance = curve.ToDistance(i / 2000.0);
        CHECK(distance >= previous - 1e-9);
        previous = distance;
    }
}

TEST_CASE("ArcLengthSpline: all the points coincide")
{
    const std::vector<glm::dvec3> points(4, glm::dvec3(0.1, 0.2, 0.3));
    for (const bool isClosed : {false, true})
    {
        for (const auto& spline : {*Spline<glm::dvec3>::FromCatmullRom(points, 0.5, isClosed),
                                   *Spline<glm::dvec3>::FromBSpline(points, isClosed),
                                   *Spline<glm::dvec3>::FromPolyline(points, isClosed)})
        {
            const ArcLengthSpline<glm::dvec3> curve(spline);
            CHECK(curve.GetLength() == 0.0);
            CHECK(curve.ToDistance(1.5) == 0.0);
            CHECK(curve.ToParameter(0.0) == 0.0);
            CHECK(curve.EvaluateAtDistance(3.0) == points.front());
        }
    }
}

TEST_CASE("ArcLengthSpline: the tolerance is limited, and huge points end")
{
    CHECK(Parabola(0.0).GetLength() == doctest::Approx(ParabolaLength(1.0)).epsilon(1e-11));
    CHECK(Parabola(100.0).GetLength() == doctest::Approx(ParabolaLength(1.0)).epsilon(1e-2));
    CHECK(Parabola(std::numeric_limits<double>::quiet_NaN()).GetLength()
          == doctest::Approx(ParabolaLength(1.0)).epsilon(1e-6));

    const std::vector<glm::dvec3> huge = {glm::dvec3(0.0), glm::dvec3(1e200, 0.0, 0.0), glm::dvec3(0.0, 1e200, 0.0),
                                          glm::dvec3(0.0)};
    const ArcLengthSpline<glm::dvec3> curve(*Spline<glm::dvec3>::FromBezier(huge));
    CHECK_FALSE(std::isfinite(curve.GetLength()));
}
