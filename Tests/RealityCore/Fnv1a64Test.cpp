#include <RealityCore/Hash/Fnv1a64.h>

#include <doctest/doctest.h>

#include <array>
#include <span>

using namespace reality::core;

TEST_CASE("Fnv1a64: published test vectors, at compile time and over bytes")
{
    static_assert(Fnv1a64::Hash("") == 0xcbf29ce484222325);
    static_assert(Fnv1a64::Hash("a") == 0xaf63dc4c8601ec8c);
    static_assert(Fnv1a64::Hash("foobar") == 0x85944171f73967e8);

    const std::array<char, 6> text{'f', 'o', 'o', 'b', 'a', 'r'};
    CHECK(Fnv1a64::Hash(std::as_bytes(std::span(text))) == 0x85944171f73967e8);
}
