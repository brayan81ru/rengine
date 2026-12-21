#include <RealityCore/Assert/Assert.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <type_traits>

using namespace reality::core;

namespace
{

int g_failures = 0;
std::string g_expression;
std::string g_message;
std::string g_file;
std::uint32_t g_line = 0;

AssertAction Record(const AssertInfo& info)
{
    ++g_failures;
    g_expression = info.m_expression;
    g_message = info.m_message;
    g_file = info.m_location.m_file;
    g_line = info.m_location.m_line;
    return AssertAction::Continue;
}

} // namespace

TEST_CASE("Assert: failures reach the replaceable handler with expression and message")
{
    const Assert::Handler previous = Assert::SetHandler(&Record);
    g_failures = 0;
    int evaluations = 0;

    REALITY_ASSERT(++evaluations == 1);
    REALITY_VERIFY(++evaluations == 2);
    REALITY_ASSERT(std::is_same_v<int, int>); // A comma inside the condition is accepted.
    CHECK(g_failures == 0);
    CHECK(evaluations == 2);

    REALITY_ASSERT(evaluations == 7);
    CHECK(g_failures == 1);
    CHECK(g_expression == "evaluations == 7");
    CHECK(g_message.empty());

    REALITY_ASSERT_MSG(evaluations < 0, "negative expected");
    CHECK(g_failures == 2);
    CHECK(g_message == "negative expected");

    CHECK(Assert::SetHandler(previous) == &Record);
}

TEST_CASE("Assert: the handler receives the location, which can be any file and line")
{
    const Assert::Handler previous = Assert::SetHandler(&Record);

    Assert::Fail("x > 0", "", SourceLocation{"Shaders/Test.hlsl", 77});
    CHECK(g_file == "Shaders/Test.hlsl");
    CHECK(g_line == 77u);

    REALITY_VERIFY(previous == nullptr && g_line == 0u);
    CHECK(g_file.ends_with("AssertTest.cpp"));
    CHECK(g_line == __LINE__ - 2);

    Assert::SetHandler(previous);
}
