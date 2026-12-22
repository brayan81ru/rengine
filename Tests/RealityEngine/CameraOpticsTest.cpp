#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Camera/CameraOptics.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <initializer_list>
#include <limits>

using namespace reality::engine;

namespace
{

constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();
constexpr float kHuge = std::numeric_limits<float>::max();

bool IsFinite(const glm::mat4& matrix)
{
    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
        {
            if (!std::isfinite(matrix[column][row]))
            {
                return false;
            }
        }
    }
    return true;
}

} // namespace

TEST_CASE("CameraOptics: the default camera is the sunny day of Filament")
{
    const CameraComponent camera;
    CHECK(CameraOptics::GetEv100(camera) == doctest::Approx(14.9658f).epsilon(1.0e-5));
    CHECK(glm::degrees(CameraOptics::GetVerticalFov(camera)) == doctest::Approx(46.397f).epsilon(1.0e-4));
    CHECK(CameraOptics::GetNearPlane(camera) == 0.1f);
}

TEST_CASE("CameraOptics: the focal length is the inverse of the field of view")
{
    for (const float degrees : {1.0f, 30.0f, 46.397f, 90.0f, 170.0f})
    {
        CameraComponent camera;
        camera.m_sensorHeight = 18.0f;
        camera.m_focalLength = CameraOptics::FocalLengthFromFov(glm::radians(degrees), camera.m_sensorHeight);
        if (camera.m_focalLength >= CameraOptics::kMinFocalLength)
        {
            CHECK(glm::degrees(CameraOptics::GetVerticalFov(camera)) == doctest::Approx(degrees).epsilon(1.0e-5));
        }
    }

    ScopedAssertRecorder asserts;
    CHECK(CameraOptics::FocalLengthFromFov(0.0f, 24.0f) == CameraOptics::kMinFocalLength);
    CHECK(CameraOptics::FocalLengthFromFov(glm::pi<float>(), 24.0f) == CameraOptics::kMinFocalLength);
    CHECK(CameraOptics::FocalLengthFromFov(kNan, 24.0f) == CameraOptics::kMinFocalLength);
    CHECK(asserts.GetCount() == 3);
}

TEST_CASE("CameraOptics: values out of range are clamped and what is not finite is the minimum")
{
    CameraComponent minimum;
    minimum.m_aperture = CameraOptics::kMinAperture;
    minimum.m_shutterSpeed = CameraOptics::kMinShutterSpeed;
    minimum.m_sensitivity = CameraOptics::kMinSensitivity;
    minimum.m_focalLength = CameraOptics::kMinFocalLength;
    minimum.m_sensorHeight = CameraOptics::kMinSensorHeight;
    minimum.m_nearPlane = CameraOptics::kMinNearPlane;

    for (const float bad : {0.0f, -1.0f, kNan, kInfinity, -kInfinity})
    {
        CameraComponent camera;
        camera.m_aperture = camera.m_shutterSpeed = camera.m_sensitivity = bad;
        camera.m_focalLength = camera.m_sensorHeight = camera.m_nearPlane = bad;
        CHECK(CameraOptics::GetEv100(camera) == CameraOptics::GetEv100(minimum));
        CHECK(CameraOptics::GetVerticalFov(camera) == CameraOptics::GetVerticalFov(minimum));
        CHECK(CameraOptics::GetNearPlane(camera) == CameraOptics::kMinNearPlane);
    }

    CameraComponent high;
    high.m_aperture = high.m_shutterSpeed = high.m_sensitivity = kHuge;
    CameraComponent maximum;
    maximum.m_aperture = CameraOptics::kMaxAperture;
    maximum.m_shutterSpeed = CameraOptics::kMaxShutterSpeed;
    maximum.m_sensitivity = CameraOptics::kMaxSensitivity;
    CHECK(CameraOptics::GetEv100(high) == CameraOptics::GetEv100(maximum));

    for (const float focal : {1.0f, kHuge})
    {
        for (const float sensor : {1.0f, kHuge})
        {
            CameraComponent camera;
            camera.m_focalLength = focal;
            camera.m_sensorHeight = sensor;
            camera.m_nearPlane = kHuge;
            CHECK(std::isfinite(CameraOptics::GetVerticalFov(camera)));
            CHECK(IsFinite(CameraOptics::MakeProjection(camera, 1.0e-3f)));
        }
    }
}

TEST_CASE("CameraOptics: reversed and infinite depth")
{
    CameraComponent camera;
    camera.m_nearPlane = 0.25f;
    const float aspect = 16.0f / 9.0f;
    const glm::mat4 projection = CameraOptics::MakeProjection(camera, aspect);
    const auto depthAt = [&projection](float distance)
    {
        const glm::vec4 clip = projection * glm::vec4(0.0f, 0.0f, -distance, 1.0f);
        CHECK(clip.w == distance);
        return clip.z / clip.w;
    };
    CHECK(depthAt(0.25f) == 1.0f);
    CHECK(depthAt(0.5f) == 0.5f);
    CHECK(depthAt(1.0e6f) > 0.0f);
    CHECK(depthAt(1.0e6f) < 1.0e-6f);

    // The top of the field of view, at the right edge of the image, is at y = w and x = w, with +Y up.
    const float tangent = std::tan(CameraOptics::GetVerticalFov(camera) * 0.5f);
    const glm::vec4 corner = projection * glm::vec4(2.0f * tangent * aspect, 2.0f * tangent, -2.0f, 1.0f);
    CHECK(corner.x / corner.w == doctest::Approx(1.0f));
    CHECK(corner.y / corner.w == doctest::Approx(1.0f));

    ScopedAssertRecorder asserts;
    CHECK(IsFinite(CameraOptics::MakeProjection(camera, 0.0f)));
    CHECK(asserts.GetCount() == 1);
}
