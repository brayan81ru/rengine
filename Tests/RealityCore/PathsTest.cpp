#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/Utf8.h>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace reality::core;

TEST_CASE("Paths: UTF-8 round trip of non ASCII names, spaces and ++")
{
    const std::string text = "C++20 dir/ñandú/日本語/🎮.rmesh";
    const auto path = Paths::FromUtf8(text);
    REQUIRE(path.has_value());
    CHECK(Paths::ToUtf8(*path) == text);
    CHECK(Paths::ToUtf8(path->filename()) == std::string("🎮.rmesh"));
    CHECK(Paths::FromUtf8("").value().empty());
}

TEST_CASE("Paths: malformed UTF-8 and embedded NUL are rejected")
{
    using namespace std::string_view_literals;
    for (const std::string_view bad : {"\x80"sv, "\xC0\xAF"sv, "\xE0\x80\x80"sv, "\xED\xA0\x80"sv,
                                       "\xF4\x90\x80\x80"sv, "\xF5\x80\x80\x80"sv, "a\xC3"sv,
                                       "\xE6\x97"sv, "\xC3("sv})
    {
        CHECK_FALSE(Utf8::IsValid(bad));
        CHECK_FALSE(Paths::FromUtf8(bad).has_value());
    }
    CHECK_FALSE(Paths::FromUtf8("a\0b"sv).has_value());
    CHECK(Utf8::IsValid("\xF4\x8F\xBF\xBF\xED\x9F\xBF\xE0\xA0\x80"sv));
}
