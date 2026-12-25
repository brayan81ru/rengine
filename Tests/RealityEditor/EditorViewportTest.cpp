#include <RealityEditor/Application/EditorCommandLine.h>
#include <RealityEditor/Application/EditorOptions.h>
#include <RealityEditor/Screenshot/PngEncoder.h>
#include <RealityEditor/Viewport/CameraInput.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEditor/Viewport/EditorCameraController.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reality::editor;

TEST_CASE("EditorCamera: orbit keeps the pivot, and a positive yaw looks to the right")
{
    EditorCamera camera;
    camera.SetPose({100000.0, 2.0, 0.0}, 0.0, 0.0);
    const glm::dvec3 pivot = camera.GetPivot();
    camera.Orbit(35.0, -20.0);
    CHECK(glm::length(camera.GetPivot() - pivot) < 1e-6);
    CHECK(camera.GetForward().x > 0.0);
    CHECK(camera.GetForward().y < 0.0);
    camera.Zoom(0.5);
    CHECK(glm::length(camera.GetPivot() - pivot) < 1e-6);
}

TEST_CASE("EditorCameraController: flying moves forward, and nothing moves without a gesture")
{
    EditorCamera camera;
    camera.SetPose({0.0, 0.0, 0.0}, 0.0, 0.0);
    EditorCameraController::Update(camera, {.move = {0.0, 0.0, 1.0}}, 1.0, 600.0);
    CHECK(camera.GetPosition() == glm::dvec3(0.0));
    EditorCameraController::Update(camera, {.gesture = CameraGesture::Fly, .move = {0.0, 0.0, 1.0}}, 1.0, 600.0);
    CHECK(camera.GetPosition().z == doctest::Approx(-5.0));
}

TEST_CASE("EditorCommandLine: reads the options and skips --cvar; a wrong one changes nothing")
{
    EditorOptions options;
    const std::vector<std::string> valid{"--cvar", "a=1", "--screenshot", "a.png", "--camera", "1,2,3,90,-10"};
    CHECK(EditorCommandLine::Parse(valid, options).empty());
    CHECK(options.isDefaultLayout);
    CHECK(options.camera->yaw == 90.0);

    const std::vector<std::string> invalid{"--screenshot-frames", "0"};
    CHECK_FALSE(EditorCommandLine::Parse(invalid, options).empty());
    CHECK(options.screenshotFrames == 60);
}

TEST_CASE("PngEncoder: signature, size and end chunk")
{
    const std::vector<std::byte> pixels(2 * 3 * 3, std::byte{200});
    const auto file = PngEncoder::EncodeRgb(pixels, 2, 3);
    REQUIRE(file.size() > 45);
    CHECK(file[1] == std::byte{'P'});
    CHECK(file[19] == std::byte{2});
    CHECK(file[23] == std::byte{3});
    // The CRC of an empty IEND is always this one.
    CHECK(file[file.size() - 4] == std::byte{0xAE});
    CHECK(file.back() == std::byte{0x82});
}
