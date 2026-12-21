#include <RealityCore/Math/Aabb.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <limits>

using namespace reality::core;

TEST_CASE_TEMPLATE("Aabb: an empty box contains nothing and is neutral for Expand", T, float, double)
{
    using Box = BasicAabb<T>;
    using Vector = typename Box::Vector;

    Box box;
    CHECK(box.IsEmpty());
    CHECK(box.GetMin().x == std::numeric_limits<T>::infinity());
    CHECK(box.GetMax().x == -std::numeric_limits<T>::infinity());
    CHECK_FALSE(box.Contains(Vector(T(0))));
    CHECK_FALSE(box.Intersects(box));
    CHECK_FALSE(box.Intersects(Box(Vector(T(-1)), Vector(T(1)))));

    box.Expand(Box());
    CHECK(box.IsEmpty());

    box.Expand(Vector(T(1), T(2), T(3)));
    CHECK_FALSE(box.IsEmpty());
    CHECK(box.GetMin() == Vector(T(1), T(2), T(3)));
    CHECK(box.GetMax() == Vector(T(1), T(2), T(3)));

    box.Expand(Box());
    CHECK(box.GetMax() == Vector(T(1), T(2), T(3)));

    Box other;
    other.Expand(box);
    CHECK(other.GetMin() == box.GetMin());
    CHECK(other.GetMax() == box.GetMax());
}

TEST_CASE_TEMPLATE("Aabb: center, extents, expansion and inclusive boundaries", T, float, double)
{
    using Box = BasicAabb<T>;
    using Vector = typename Box::Vector;

    Box box(Vector(T(-1), T(0), T(2)), Vector(T(3), T(4), T(4)));
    CHECK(box.GetCenter() == Vector(T(1), T(2), T(3)));
    CHECK(box.GetExtents() == Vector(T(2), T(2), T(1)));

    CHECK(box.Contains(box.GetMin()));
    CHECK(box.Contains(box.GetMax()));
    CHECK_FALSE(box.Contains(Vector(T(1), T(2), T(4.5))));

    // Touching faces intersect; separation in a single axis does not.
    CHECK(box.Intersects(Box(Vector(T(3), T(0), T(2)), Vector(T(5), T(1), T(3)))));
    CHECK_FALSE(box.Intersects(Box(Vector(T(0), T(5), T(2)), Vector(T(1), T(6), T(3)))));

    box.Expand(Vector(T(-2), T(5), T(3)));
    CHECK(box.GetMin() == Vector(T(-2), T(0), T(2)));
    CHECK(box.GetMax() == Vector(T(3), T(5), T(4)));
}

#if !REALITY_SHIPPING
TEST_CASE("Aabb: inverted bounds are a programmer error")
{
    const ScopedAssertRecorder recorder;
    const Aabb box(glm::vec3(1.0f), glm::vec3(0.0f));
    CHECK(box.IsEmpty());
    CHECK(recorder.GetCount() == 1u);
}
#endif
