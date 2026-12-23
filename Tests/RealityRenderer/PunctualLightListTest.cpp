#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"

#include "ForwardPlus/PunctualLightDistance.h"
#include "ForwardPlus/PunctualLightList.h"
#include "Shadows/LocalShadowView.h"

#include <RealityRenderer/Scene/RelativeCamera.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace reality::renderer;

namespace
{

// At origin, looking along -Z with 90 degrees.
RelativeCamera MakeCamera(const glm::dvec3& origin = glm::dvec3(0.0))
{
    RelativeCamera camera;
    camera.origin = origin;
    camera.projection = glm::mat4(0.0f);
    camera.projection[0][0] = camera.projection[1][1] = 1.0f;
    camera.projection[2][3] = -1.0f;
    camera.projection[3][2] = 0.1f;
    camera.viewProjection = camera.projection;
    camera.exposure = 0.5f;
    return camera;
}

PunctualLightProxy& AddLight(SceneProxy& scene, const glm::dvec3& position, float intensity = 10.0f, float range = 2.0f)
{
    PunctualLightProxy& light = scene.punctualLights.emplace_back();
    light.position = position;
    light.intensity = intensity;
    light.range = range;
    return light;
}

} // namespace

TEST_CASE("PunctualLightList: a point light, relative to the camera and with the exposure")
{
    const glm::dvec3 origin(1.0e6, 20.0, -1.0e6);
    SceneProxy scene;
    AddLight(scene, origin + glm::dvec3(0.25, 0.5, -4.0)).color = glm::vec3(1.0f, 0.5f, 0.25f);
    PunctualLightList list;
    list.Build(scene, MakeCamera(origin), PunctualLightDistance{}, {});
    REQUIRE(list.GetLights().size() == 1);
    const PunctualLightData& data = list.GetLights()[0];
    CHECK(data.position == glm::vec3(0.25f, 0.5f, -4.0f));
    CHECK(data.intensity == glm::vec3(5.0f, 2.5f, 1.25f));
    CHECK(data.range == 2.0f);
    CHECK(data.inverseSquaredRange == 0.25f);
    CHECK(data.angleScale == 0.0f);
    CHECK(data.angleOffset == 1.0f);
    CHECK(data.cosOuterAngle == -1.0f);
}

TEST_CASE("PunctualLightList: a spot goes from its inner angle to the outer one, also if they are the same")
{
    SceneProxy scene;
    for (const float inner : {0.2f, 0.6f})
    {
        PunctualLightProxy& light = AddLight(scene, {0.0, 0.0, -4.0});
        light.type = PunctualLightType::Spot;
        light.direction = glm::vec3(1.0f, 0.0f, 0.0f);
        light.innerAngle = inner;
        light.outerAngle = 0.6f;
    }
    PunctualLightList list;
    list.Build(scene, MakeCamera(), PunctualLightDistance{}, {});
    REQUIRE(list.GetLights().size() == 2);
    for (const PunctualLightData& data : list.GetLights())
    {
        const auto getCone = [&](float angle) { return std::cos(angle) * data.angleScale + data.angleOffset; };
        CHECK(std::abs(getCone(0.6f)) < 1.0e-3f);
        CHECK(getCone(0.61f) < 0.0f);
        CHECK(getCone(0.0f) >= 1.0f);
        CHECK(data.cosOuterAngle == doctest::Approx(std::cos(0.6f)));
        CHECK(data.sinOuterAngle == doctest::Approx(std::sin(0.6f)));
        CHECK(data.direction == glm::vec3(1.0f, 0.0f, 0.0f));
    }
    CHECK(std::cos(0.2f) * list.GetLights()[0].angleScale + list.GetLights()[0].angleOffset == doctest::Approx(1.0f));
}

TEST_CASE("PunctualLightList: only those that give light in the view, in the order of the scene")
{
    SceneProxy scene;
    AddLight(scene, {0.0, 0.0, -5.0}, 0.0f);
    AddLight(scene, {0.0, 0.0, -5.0}, -1.0f);
    AddLight(scene, {0.0, 0.0, -5.0}, 1.0f, 0.0f);
    AddLight(scene, {0.0, 0.0, -5.0}, std::nanf(""));
    AddLight(scene, {0.0, 0.0, 3.0}, 1.0f); // Behind.
    AddLight(scene, {20.0, 0.0, -5.0}, 1.0f); // To the side.
    AddLight(scene, {0.0, 0.0, 1.0}, 4.0f); // Behind, but it reaches the view.
    AddLight(scene, {0.0, 0.0, -9.0}, 6.0f);
    AddLight(scene, {6.0, 0.0, -5.0}, 8.0f); // Partly in the view.
    PunctualLightList list;
    list.Build(scene, MakeCamera(), PunctualLightDistance{}, {});
    REQUIRE(list.GetLights().size() == 3);
    CHECK(list.GetLights()[0].intensity.r == 2.0f);
    CHECK(list.GetLights()[1].intensity.r == 3.0f);
    CHECK(list.GetLights()[2].intensity.r == 4.0f);
    list.Build({}, MakeCamera(), PunctualLightDistance{}, {});
    CHECK(list.GetLights().empty());
}

TEST_CASE("PunctualLightList: with too many, the most important ones stay in the order of the scene")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    constexpr std::uint32_t kMax = PunctualLightList::kMaxLights;
    SceneProxy scene;
    // The first ones are too weak, except one that contains the camera, and one that is strong.
    for (std::uint32_t i = 0; i < 10; ++i)
    {
        AddLight(scene, {0.0, 0.0, -5.0}, 1.0f);
    }
    scene.punctualLights[3].range = 6.0f;
    scene.punctualLights[7].intensity = 1000.0f;
    for (std::uint32_t i = 0; i < kMax - 2; ++i)
    {
        AddLight(scene, {0.0, 0.0, -10.0}, 100.0f + static_cast<float>(i));
    }
    PunctualLightList list;
    for (int frame = 0; frame < 2; ++frame)
    {
        list.Build(scene, MakeCamera(), PunctualLightDistance{}, {});
        REQUIRE(list.GetLights().size() == kMax);
        CHECK(list.GetLights()[0].range == 6.0f);
        CHECK(list.GetLights()[1].intensity.r == 500.0f);
        std::uint32_t wrong = 0;
        for (std::uint32_t i = 2; i < kMax; ++i)
        {
            wrong += list.GetLights()[i].intensity.r == (100.0f + static_cast<float>(i - 2)) * 0.5f ? 0u : 1u;
        }
        CHECK(wrong == 0);
    }
    CHECK(sink->m_entries.size() == 1);
}

TEST_CASE("PunctualLightList: each light has its shadow, and fades out by its distance to the camera")
{
    SceneProxy scene;
    AddLight(scene, {0.0, 0.0, 50.0}); // Behind the camera.
    AddLight(scene, {0.0, 0.0, -10.0}).maxDistance = 20.0f;
    AddLight(scene, {0.0, 0.0, -18.0}).maxDistance = 20.0f; // In the middle of its fade, which starts at 16.
    AddLight(scene, {0.0, 0.0, -20.0}).maxDistance = 20.0f;
    AddLight(scene, {0.0, 0.0, -30.0}, 10.0f, 5.0f);
    const std::vector<std::uint32_t> shadows{0, 1, 2, 3, LocalShadowView::kNoShadow};
    PunctualLightList list;
    list.Build(scene, MakeCamera(), PunctualLightDistance{}, shadows);
    REQUIRE(list.GetLights().size() == 3);
    CHECK(list.GetLights()[0].shadow == 1);
    CHECK(list.GetLights()[0].intensity.x == doctest::Approx(5.0f));
    CHECK(list.GetLights()[1].shadow == 2);
    CHECK(list.GetLights()[1].intensity.x == doctest::Approx(2.5f));
    CHECK(list.GetLights()[2].shadow == LocalShadowView::kNoShadow);

    // The limit of all of them, and no jump on the way.
    PunctualLightDistance distance;
    distance.maxDistance = 25.0f;
    list.Build(scene, MakeCamera(), distance, {});
    CHECK(list.GetLights().size() == 2);
    float previous = 5.0f;
    for (int i = 0; i <= 400; ++i)
    {
        scene.punctualLights[1].position.z = -15.0 - 6.0 * i / 400.0;
        list.Build(scene, MakeCamera(), PunctualLightDistance{}, {});
        const std::size_t count = list.GetLights().size();
        const float intensity = count == 3 ? list.GetLights()[0].intensity.x : 0.0f;
        CHECK(intensity <= previous);
        CHECK(previous - intensity < 0.04f);
        previous = intensity;
    }
    CHECK(previous == 0.0f);
}
