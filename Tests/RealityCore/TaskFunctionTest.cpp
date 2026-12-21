#include <RealityCore/Threading/TaskFunction.h>

#include "AllocationCounter.h"

#include <doctest/doctest.h>

#include <memory>
#include <utility>

using namespace reality::core;

TEST_CASE("TaskFunction: default is empty")
{
    TaskFunction function;
    CHECK_FALSE(static_cast<bool>(function));
}

TEST_CASE("TaskFunction: holds move-only captures without allocating")
{
    auto value = std::make_unique<int>(7);
    int result = 0;
    const std::size_t before = AllocationCounter::GetCount();
    TaskFunction first = [owned = std::move(value), &result] { result = *owned; };
    TaskFunction second = std::move(first);
    TaskFunction third;
    third = std::move(second);
    third();
    CHECK(AllocationCounter::GetCount() == before);
    CHECK_FALSE(static_cast<bool>(first));
    CHECK_FALSE(static_cast<bool>(second));
    CHECK(result == 7);
}

TEST_CASE("TaskFunction: destroys the captures exactly once")
{
    const auto token = std::make_shared<int>(0);
    {
        TaskFunction first = [token] {};
        TaskFunction second = std::move(first);
        CHECK(token.use_count() == 2);
        second = TaskFunction([token] {});
        CHECK(token.use_count() == 2);
    }
    CHECK(token.use_count() == 1);
}
