#include "PunctualVisibilityReference.h"

#include <doctest/doctest.h>

#include <array>

TEST_CASE("PunctualVisibilityReference: the segments give the same as the exact formula of an edge")
{
    // The light at the height of 4 and a half plane, x < 0, at the one of caster.
    constexpr double kReceiver = 4.0;
    const glm::dvec3 light(0.0, kReceiver, 0.0);
    for (const double sourceRadius : {0.01, 0.1})
    {
        for (const double caster : {1.0, 3.0})
        {
            const double height = kReceiver - caster;
            const std::array<PunctualVisibilityReference::Triangle, 2> edge{
                {{{0.0, height, -100.0}, {0.0, height, 100.0}, {-100.0, height, -100.0}},
                 {{-100.0, height, 100.0}, {0.0, height, 100.0}, {-100.0, height, -100.0}}}};
            const double radius = PunctualVisibilityReference::GetPenumbraRadius(sourceRadius, caster, kReceiver);
            for (const double x : {-1.5, -0.9, -0.4, 0.0, 0.3, 0.8, 1.2})
            {
                const double offset = x * radius; // In the plane of the edge.
                const glm::dvec3 origin(offset * kReceiver / caster, 0.0, 0.0);
                const double traced = PunctualVisibilityReference::Trace(edge, origin, light, sourceRadius, 4096);
                CHECK(traced == doctest::Approx(SunVisibilityReference::GetHalfPlane(offset, radius)).epsilon(0.01));
            }
        }
    }
}
