#include <RealityCore/Math/ColorText.h>

#include <doctest/doctest.h>

using reality::core::ColorText;

TEST_CASE("ColorText: sRGB to linear, with the opacity as it is")
{
    CHECK(ColorText::Parse("#000000") == glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    CHECK(ColorText::Parse("FFffFF") == glm::vec4(1.0f));

    const auto color = ColorText::Parse("#800A0B80");
    REQUIRE(color.has_value());
    CHECK(color->r == doctest::Approx(0.2158605).epsilon(1e-5));
    CHECK(color->g == doctest::Approx(10.0 / 255.0 / 12.92).epsilon(1e-5)); // Linear part of the curve.
    CHECK(color->b == doctest::Approx(0.003346536).epsilon(1e-5)); // First value of the power part.
    CHECK(color->a == doctest::Approx(128.0 / 255.0));
}

TEST_CASE("ColorText: anything else is rejected")
{
    for (const char* text : {"", "#", "#FFF", "#FFFFF", "#FFFFFFF", "#FFFFFFFFF", "##FFFFFF", "#GG0000",
                             "#00000 ", " #000000", "0x000000", "#-10000", "#FF00FF0G"})
    {
        CAPTURE(text);
        CHECK_FALSE(ColorText::Parse(text).has_value());
    }
}
