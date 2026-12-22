#include <RealityCore/NodeGraph/CodeNumber.h>

#include <doctest/doctest.h>

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>

using namespace reality::core;

TEST_CASE("CodeNumber: the shortest text, the same on every platform")
{
    CHECK(CodeNumber::Format(0.0f) == "0.0");
    CHECK(CodeNumber::Format(-0.0f) == "-0.0");
    CHECK(CodeNumber::Format(1.0f) == "1.0");
    CHECK(CodeNumber::Format(-2.5f) == "-2.5");
    CHECK(CodeNumber::Format(0.1f) == "0.1");
    CHECK(CodeNumber::Format(0.1) == "0.1");
    CHECK(CodeNumber::Format(100.0f) == "100.0");
    CHECK(CodeNumber::Format(10000.0f) == "10000.0");
    CHECK(CodeNumber::Format(100000.0f) == "1e+05");
    CHECK(CodeNumber::Format(120000.0f) == "120000.0");
    CHECK(CodeNumber::Format(1.0e20f) == "1e+20");
    CHECK(CodeNumber::Format(1.0e20) == "1e+20");
    CHECK(CodeNumber::Format(0.001f) == "0.001");
    CHECK(CodeNumber::Format(0.0001f) == "1e-04");
    CHECK(CodeNumber::Format(1.5e-7f) == "1.5e-07");
    CHECK(CodeNumber::Format(123.456f) == "123.456");
    CHECK(CodeNumber::Format(16777216.0f) == "16777216.0");
    CHECK(CodeNumber::Format(1.0 / 3.0) == "0.3333333333333333");
    CHECK(CodeNumber::Format(std::numeric_limits<float>::max()) == "3.4028235e+38");
    CHECK(CodeNumber::Format(std::numeric_limits<float>::denorm_min()) == "1e-45");
    CHECK(CodeNumber::Format(std::numeric_limits<double>::lowest()) == "-1.7976931348623157e+308");
}

TEST_CASE("CodeNumber: parses back to the same bits")
{
    for (std::uint64_t index = 0; index < 20000; ++index)
    {
        const auto bits = static_cast<std::uint32_t>(index * 214749u);
        const float value = std::bit_cast<float>(bits);
        if ((bits & 0x7F800000u) == 0x7F800000u)
        {
            continue; // Not finite.
        }
        const std::string text = CodeNumber::Format(value);
        REQUIRE(std::bit_cast<std::uint32_t>(std::strtof(text.c_str(), nullptr)) == bits);
        REQUIRE(text.find_first_of(".e") != std::string::npos);
    }
}
