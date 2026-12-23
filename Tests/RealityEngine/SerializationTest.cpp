#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/Reflection/EngineTypes.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TagComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>

using namespace reality;
using namespace reality::engine;

TEST_CASE("Engine components survive a round trip through an archive")
{
    core::TypeRegistry registry;
    ScopedAssertRecorder recorder;
    EngineTypes::Register(registry);
    registry.Freeze();
    CHECK(recorder.GetCount() == 0);
    const core::ArchiveSerializer serializer(registry);

    World world;
    const Entity source = world.Create();
    core::WorldTransform local;
    local.m_position = {1.0e6 + 0.125, -2.0, 3.0};
    local.m_rotation = glm::angleAxis(0.5, glm::dvec3(1.0, 0.0, 0.0));
    local.m_scale = {1.0, 2.0, 3.0};
    REQUIRE(world.GetTransforms().Add(source, {.m_local = local, .m_mobility = Mobility::Stationary, .m_layer = 7})
            == TransformResult::Success);

    const auto transformBytes = serializer.Write(world.GetRegistry().get<TransformComponent>(source));
    REQUIRE(transformBytes.has_value());
    TransformComponent transform;
    REQUIRE(serializer.Read(*transformBytes, transform) == core::ArchiveReadResult::Success);
    CHECK(transform.GetLocal().m_position == local.m_position);
    CHECK(transform.GetLocal().m_rotation == local.m_rotation);
    CHECK(transform.GetLocal().m_scale == local.m_scale);
    CHECK(transform.GetMobility() == Mobility::Stationary);
    CHECK(transform.GetLayer() == 7);

    TagComponent tags;
    tags.Add(Tag::FromName("Player"));
    tags.Add(Tag::FromName("Enemy"));
    const auto tagBytes = serializer.Write(tags);
    REQUIRE(tagBytes.has_value());
    TagComponent loadedTags;
    REQUIRE(serializer.Read(*tagBytes, loadedTags) == core::ArchiveReadResult::Success);
    CHECK(std::ranges::equal(loadedTags.GetTags(), tags.GetTags()));

    const CameraComponent camera{.m_aperture = 2.8f, .m_focalLength = 50.0f, .m_nearPlane = 0.25f};
    CameraComponent loadedCamera;
    REQUIRE(serializer.Read(serializer.Write(camera).value(), loadedCamera) == core::ArchiveReadResult::Success);
    CHECK(loadedCamera.m_aperture == 2.8f);
    CHECK(loadedCamera.m_focalLength == 50.0f);
    CHECK(loadedCamera.m_nearPlane == 0.25f);

    const DirectionalLightComponent light{.m_color = {0.5f, 0.25f, 1.0f}, .m_illuminance = 10.0f, .m_castShadows = false};
    DirectionalLightComponent loadedLight;
    REQUIRE(serializer.Read(serializer.Write(light).value(), loadedLight) == core::ArchiveReadResult::Success);
    CHECK(loadedLight.m_color == light.m_color);
    CHECK(loadedLight.m_illuminance == 10.0f);
    CHECK_FALSE(loadedLight.m_castShadows);

    const PointLightComponent point{.m_color = {1.0f, 0.5f, 0.25f},
                                    .m_intensity = 42.0f,
                                    .m_unit = LightUnit::Candela,
                                    .m_range = 3.0f,
                                    .m_sourceRadius = 0.2f,
                                    .m_maxDistance = 60.0f,
                                    .m_maxShadowDistance = 25.0f,
                                    .m_castShadows = false};
    PointLightComponent loadedPoint;
    REQUIRE(serializer.Read(serializer.Write(point).value(), loadedPoint) == core::ArchiveReadResult::Success);
    CHECK(loadedPoint.m_color == point.m_color);
    CHECK(loadedPoint.m_intensity == 42.0f);
    CHECK(loadedPoint.m_unit == LightUnit::Candela);
    CHECK(loadedPoint.m_range == 3.0f);
    CHECK(loadedPoint.m_sourceRadius == 0.2f);
    CHECK(loadedPoint.m_maxDistance == 60.0f);
    CHECK(loadedPoint.m_maxShadowDistance == 25.0f);
    CHECK_FALSE(loadedPoint.m_castShadows);

    const SpotLightComponent spot{.m_color = {0.25f, 0.5f, 1.0f},
                                  .m_intensity = 7.0f,
                                  .m_unit = LightUnit::Candela,
                                  .m_range = 4.0f,
                                  .m_sourceRadius = 0.3f,
                                  .m_maxDistance = 70.0f,
                                  .m_maxShadowDistance = 35.0f,
                                  .m_innerAngle = 10.0f,
                                  .m_outerAngle = 20.0f,
                                  .m_isFocused = false,
                                  .m_castShadows = false};
    SpotLightComponent loadedSpot;
    REQUIRE(serializer.Read(serializer.Write(spot).value(), loadedSpot) == core::ArchiveReadResult::Success);
    CHECK(loadedSpot.m_color == spot.m_color);
    CHECK(loadedSpot.m_intensity == 7.0f);
    CHECK(loadedSpot.m_unit == LightUnit::Candela);
    CHECK(loadedSpot.m_range == 4.0f);
    CHECK(loadedSpot.m_sourceRadius == 0.3f);
    CHECK(loadedSpot.m_maxDistance == 70.0f);
    CHECK(loadedSpot.m_maxShadowDistance == 35.0f);
    CHECK(loadedSpot.m_innerAngle == 10.0f);
    CHECK(loadedSpot.m_outerAngle == 20.0f);
    CHECK_FALSE(loadedSpot.m_isFocused);
    CHECK_FALSE(loadedSpot.m_castShadows);

    const EnvironmentComponent environment{.m_skyTexture = core::AssetId::FromPath("Sky.dds"),
                                           .m_skyColor = {0.5f, 0.25f, 1.0f},
                                           .m_skyIntensity = 2.0f,
                                           .m_skyRotation = -90.0f};
    EnvironmentComponent loadedEnvironment;
    REQUIRE(serializer.Read(serializer.Write(environment).value(), loadedEnvironment)
            == core::ArchiveReadResult::Success);
    CHECK(loadedEnvironment.m_skyTexture == environment.m_skyTexture);
    CHECK(loadedEnvironment.m_skyColor == environment.m_skyColor);
    CHECK(loadedEnvironment.m_skyIntensity == 2.0f);
    CHECK(loadedEnvironment.m_skyRotation == -90.0f);

    const MeshComponent mesh{.m_mesh = core::AssetId::FromPath("A.rmesh"),
                             .m_materials = {core::AssetId{}, core::AssetId::FromPath("B.rmat")},
                             .m_isVisible = false,
                             .m_castShadows = false};
    MeshComponent loadedMesh;
    REQUIRE(serializer.Read(serializer.Write(mesh).value(), loadedMesh) == core::ArchiveReadResult::Success);
    CHECK(loadedMesh.m_mesh == mesh.m_mesh);
    CHECK(loadedMesh.m_materials == mesh.m_materials);
    CHECK_FALSE(loadedMesh.m_isVisible);
    CHECK_FALSE(loadedMesh.m_castShadows);
}
