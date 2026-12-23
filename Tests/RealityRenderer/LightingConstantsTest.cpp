#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"

#include "Lighting/LightingPass.h"

#include <doctest/doctest.h>

#include <cmath>
#include <memory>
#include <vector>

using namespace reality::renderer;

namespace
{

// red: to recognize it.
DirectionalLightProxy MakeLight(float illuminance, float red = 1.0f)
{
    DirectionalLightProxy light;
    light.illuminance = illuminance;
    light.color = glm::vec3(red, 0.5f, 0.25f);
    return light;
}

} // namespace

TEST_CASE("LightingPass: the constants of a light have the exposure and point to it")
{
    DirectionalLightProxy light = MakeLight(100000.0f);
    light.direction = glm::normalize(glm::vec3(1.0f, -2.0f, 0.5f));
    light.angularRadius = 0.0047f;
    const LightingConstants constants = LightingPass::MakeConstants({&light, 1}, 0.001f, std::nullopt);
    CHECK(constants.directionalLightCount == 1);
    const DirectionalLightData& data = constants.directionalLights[0];
    CHECK(data.toLight == -light.direction);
    CHECK(data.illuminance.r == doctest::Approx(100.0f));
    CHECK(data.illuminance.g == doctest::Approx(50.0f));
    CHECK(data.illuminance.b == doctest::Approx(25.0f));
    CHECK(data.cosAngularRadius == doctest::Approx(std::cos(0.0047f)));
    CHECK(data.sinAngularRadius == doctest::Approx(std::sin(0.0047f)));

    CHECK(LightingPass::MakeConstants({}, 1.0f, std::nullopt).directionalLightCount == 0);
}

TEST_CASE("LightingPass: the brightest lights are used, in order, and it is said once if there are more")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    std::vector<DirectionalLightProxy> lights{MakeLight(0.0f, 1.0f),  MakeLight(10.0f, 2.0f), MakeLight(30.0f, 3.0f),
                                              MakeLight(10.0f, 4.0f), MakeLight(-5.0f, 5.0f), MakeLight(20.0f, 6.0f)};
    const auto check = [&](std::initializer_list<float> expected) {
        const LightingConstants constants = LightingPass::MakeConstants(lights, 1.0f, std::nullopt);
        REQUIRE(constants.directionalLightCount == expected.size());
        std::size_t i = 0;
        for (const float id : expected)
        {
            const DirectionalLightData& data = constants.directionalLights[i++];
            CHECK(data.illuminance.r / (data.illuminance.g * 2.0f) == doctest::Approx(id));
        }
    };
    check({3.0f, 6.0f, 2.0f, 4.0f});
    CHECK(sink->m_entries.empty());

    lights.push_back(MakeLight(10.0f, 7.0f)); // As bright as the last one: the first ones stay.
    check({3.0f, 6.0f, 2.0f, 4.0f});
    lights.push_back(MakeLight(25.0f, 8.0f));
    check({3.0f, 8.0f, 6.0f, 2.0f});
    CHECK(sink->m_entries.size() == 1);
}

// After the previous one, because the warning is logged once in the whole run.
TEST_CASE("LightingPass: the light with shadows is found in its new place")
{
    using Constants = LightingConstants;
    const std::vector<DirectionalLightProxy> lights{MakeLight(10.0f), MakeLight(30.0f), MakeLight(20.0f),
                                                    MakeLight(5.0f),  MakeLight(1.0f),  MakeLight(0.0f)};
    CHECK(LightingPass::MakeConstants(lights, 1.0f, std::nullopt).shadowedDirectionalLight == Constants::kNoLight);
    CHECK(LightingPass::MakeConstants(lights, 1.0f, 0).shadowedDirectionalLight == 2);
    CHECK(LightingPass::MakeConstants(lights, 1.0f, 1).shadowedDirectionalLight == 0);
    // It is not one of the brightest.
    CHECK(LightingPass::MakeConstants(lights, 1.0f, 4).shadowedDirectionalLight == Constants::kNoLight);
}
