#include <RealityCore/CVar/CVarText.h>

#include <doctest/doctest.h>

#include <bit>
#include <cstdint>
#include <limits>
#include <string>

using namespace reality::core;

namespace
{

bool Fails(CVarType type, std::string_view text)
{
    return !CVarText::Parse(type, text).has_value();
}

} // namespace

TEST_CASE("CVarText: canonical forms")
{
    CHECK(CVarText::Format(CVarValue(true)) == "true");
    CHECK(CVarText::Format(CVarValue(false)) == "false");
    CHECK(CVarText::Format(CVarValue(-2048)) == "-2048");
    CHECK(CVarText::Format(CVarValue(0.1f)) == "0.1");
    CHECK(CVarText::Format(CVarValue(std::string(" a b "))) == " a b ");
    CHECK(std::get<bool>(*CVarText::Parse(CVarType::Bool, "1")));
    CHECK_FALSE(std::get<bool>(*CVarText::Parse(CVarType::Bool, "0")));
    CHECK(std::get<std::int32_t>(*CVarText::Parse(CVarType::Int, "-2147483648")) ==
          std::numeric_limits<std::int32_t>::min());
    CHECK(std::get<float>(*CVarText::Parse(CVarType::Float, "-1.5e2")) == -150.0f);
    CHECK(std::get<float>(*CVarText::Parse(CVarType::Float, ".5")) == 0.5f);
    CHECK(std::get<std::string>(*CVarText::Parse(CVarType::String, "")).empty());
}

TEST_CASE("CVarText: malformed, out of range and non-finite texts are refused")
{
    for (const char* text : {"", "True", "yes", "2", " 1"})
    {
        CHECK_MESSAGE(Fails(CVarType::Bool, text), text);
    }
    for (const char* text : {"", " 1", "1 ", "+1", "1.0", "0x10", "2147483648"})
    {
        CHECK_MESSAGE(Fails(CVarType::Int, text), text);
    }
    for (const char* text : {"", ".", "-", " 1", "1 ", "+1", "1,5", "1e", "1e+", "0x1p3", "inf", "nan", "1e39",
                             "-1e39", "1e-100", "1.5f"})
    {
        CHECK_MESSAGE(Fails(CVarType::Float, text), text);
    }
}

TEST_CASE("CVarText: floats round-trip to the same bits")
{
    const auto check = [](std::uint32_t bits) {
        const float value = std::bit_cast<float>(bits);
        const auto parsed = CVarText::Parse(CVarType::Float, CVarText::Format(CVarValue(value)));
        return parsed.has_value() && std::bit_cast<std::uint32_t>(std::get<float>(*parsed)) == bits;
    };
    // Zeros, extremes, subnormals and a value that double rounding gets wrong (7.038531e-26).
    for (const std::uint32_t bits : {0x00000000u, 0x80000000u, 0x00000001u, 0x007fffffu, 0x00800000u, 0x7f7fffffu,
                                     0xff7fffffu, 0x15ae43fdu})
    {
        CHECK_MESSAGE(check(bits), bits);
    }
    int failures = 0;
    for (std::uint64_t bits = 0; bits <= 0xffffffffu; bits += 65521u)
    {
        const auto value = static_cast<std::uint32_t>(bits);
        const bool isFinite = (value & 0x7f800000u) != 0x7f800000u;
        failures += isFinite && !check(value) ? 1 : 0;
    }
    CHECK(failures == 0);
}
