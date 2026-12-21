#include <RealityCore/Reflection/ArrayAccess.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reality::core;

TEST_CASE("ArrayAccess: size, resize and elements of a std::vector")
{
    std::vector<std::string> names{"a"};
    const ArrayAccess access = ArrayAccess::Of<std::vector<std::string>>();

    CHECK(access.m_getSize(&names) == 1u);
    access.m_resize(&names, 3);
    REQUIRE(names.size() == 3u);
    CHECK(names[2].empty());

    *static_cast<std::string*>(access.m_getElement(&names, 2)) = "c";
    CHECK(names[2] == "c");
    CHECK(*static_cast<const std::string*>(access.m_getConstElement(&names, 0)) == "a");

    access.m_resize(&names, 0);
    CHECK(names.empty());
}
