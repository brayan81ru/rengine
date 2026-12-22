#include "BackgroundColor.h"
#include "ProceduralTexture.h"
#include "SandboxLayout.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <set>

using namespace reality::sandbox;

TEST_CASE("Sandbox: background colors are linear")
{
    const glm::vec3 red = BackgroundColor::ToLinear(0.0f, 1.0f, 1.0f);
    CHECK(red.x == doctest::Approx(1.0f));
    CHECK(red.y == 0.0f);
    CHECK(red.z == 0.0f);
    const glm::vec3 blue = BackgroundColor::ToLinear(-120.0f, 1.0f, 1.0f);
    CHECK(blue.z == doctest::Approx(1.0f));
    CHECK(blue.x == doctest::Approx(0.0f));
    // sRGB 0.5 is about 0.214 linear.
    CHECK(BackgroundColor::ToLinear(90.0f, 0.0f, 0.5f).y == doctest::Approx(0.214f).epsilon(0.01));
}

TEST_CASE("Sandbox: every texture of the gallery is different")
{
    std::set<std::vector<ProceduralTexture::Texel>> images;
    for (std::uint32_t number = 0; number < 64; ++number)
    {
        const auto texels = ProceduralTexture::Generate(number, 32);
        REQUIRE(texels.size() == 32 * 32);
        images.insert(texels);
    }
    CHECK(images.size() == 64);
}

TEST_CASE("Sandbox: the thumbnails fit in the window without overlapping")
{
    for (const std::uint32_t width : {64u, 320u, 1280u})
    {
        const SandboxLayout layout({width, 480}, 64, SandboxState{});
        REQUIRE(layout.GetThumbnails().size() == 64);
        float right = 0.0f;
        for (const ScreenRect& rect : layout.GetThumbnails())
        {
            CHECK(rect.size.x >= 0.0f);
            CHECK(rect.position.x >= right);
            right = rect.position.x + rect.size.x;
        }
        CHECK(right <= static_cast<float>(width) + 0.01f);
    }
}
