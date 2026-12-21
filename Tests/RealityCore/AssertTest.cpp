#include <RealityCore/Assert/Assert.h>

#include <doctest/doctest.h>

#include <string>
#include <type_traits>

using namespace reality::core;

namespace
{

int g_failures = 0;
std::string g_expression;
std::string g_message;

AssertAction Record(const AssertInfo& info)
{
    ++g_failures;
    g_expression = info.m_expression;
    g_message = info.m_message;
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
