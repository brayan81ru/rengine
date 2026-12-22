#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityCore/Platform/Utf8.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace reality::core;

TEST_CASE("PlatformCommandLine: the arguments are available as UTF-8")
{
    const auto arguments = PlatformCommandLine::GetArguments();
    REQUIRE(arguments);
    for (const std::string& argument : *arguments)
    {
        CHECK(Utf8::IsValid(argument));
    }
}

// Needs known arguments, so it only runs through the CTest test RealityCore.CommandLine, which
// passes the ones below.
TEST_CASE("PlatformCommandLine: the arguments of the process arrive unchanged" * doctest::skip())
{
    const std::vector<std::string> expected = {"ñandú 日本 🎮", "", "a b=c d", "--cvar", "t.Name=ñ"};
    const auto arguments = PlatformCommandLine::GetArguments();
    REQUIRE(arguments);
    REQUIRE(arguments->size() > expected.size());
    CHECK(std::equal(expected.rbegin(), expected.rend(), arguments->rbegin()));
    // The program name is not included.
    CHECK(arguments->front().starts_with("--"));
}
