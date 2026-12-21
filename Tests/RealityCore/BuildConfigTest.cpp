#include <doctest/doctest.h>

TEST_CASE("Development test builds are never Shipping builds")
{
    CHECK(REALITY_SHIPPING == 0);
}
