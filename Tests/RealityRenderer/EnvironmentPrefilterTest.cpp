#include "Environment/EnvironmentPrefilter.h"

#include <doctest/doctest.h>

using reality::renderer::EnvironmentPrefilter;

TEST_CASE("EnvironmentPrefilter: the roughness of each mip is the inverse of the mip of each roughness")
{
    CHECK(EnvironmentPrefilter::GetPerceptualRoughness(0, 1) == 0.0f);
    for (const std::uint32_t mipCount : {2u, 5u, 7u})
    {
        const float maxLod = static_cast<float>(mipCount - 1);
        CHECK(EnvironmentPrefilter::GetPerceptualRoughness(0, mipCount) == 0.0f);
        CHECK(EnvironmentPrefilter::GetPerceptualRoughness(mipCount - 1, mipCount) == 1.0f);
        for (std::uint32_t mip = 0; mip < mipCount; ++mip)
        {
            const float roughness = EnvironmentPrefilter::GetPerceptualRoughness(mip, mipCount);
            CHECK(maxLod * roughness * (2.0f - roughness) == doctest::Approx(static_cast<float>(mip)));
        }
    }
}
