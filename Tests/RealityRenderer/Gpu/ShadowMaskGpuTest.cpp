// The mask of the shadow of the Sun, in an image of SceneRenderer: with the normal that comes from the depth, and with the
// levels of detail that the image and the maps choose, each one its own.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <map>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;

namespace
{

constexpr std::uint32_t kSize = 512;

// Spheres of radius 1 with levels of detail, whose errors are the real ones.
std::vector<std::byte> MakeLodSphere()
{
    std::vector<MeshSource> lods;
    std::vector<float> errors;
    for (const std::uint32_t rows : {96u, 48u, 24u, 12u, 6u})
    {
        lods.push_back(MeshSource::Sphere(rows));
        const double cosine = std::cos(0.5 * std::numbers::pi / rows);
        errors.push_back(lods.size() == 1 ? 0.0f : static_cast<float>(1.0 - cosine * cosine));
    }
    return MeshSource::Build(lods, errors);
}

struct MaskFixture : RendererFixture
{
    explicit MaskFixture(rhi::Device& usedDevice)
        : RendererFixture(usedDevice, nvrhi::Format::RGBA32_FLOAT, kSize, kSize)
    {
        scene.directionalLights.resize(1);
        scene.directionalLights[0].illuminance = 1.0f;
        const AssetId material = AddMaterial("Opaque", MaterialBuilder());
        renderer::MeshProxy& ground = AddInstance(AddMesh("Quad", MeshSource::Quad()), material, glm::dvec3(0.0));
        ground.world.m_scale = {400.0, 400.0, 1.0};
        ground.world.m_rotation = glm::angleAxis(-0.5 * std::numbers::pi, glm::dvec3(1.0, 0.0, 0.0));
        ground.isMovable = false;
        const AssetId sphere = AddMesh("Sphere", MakeLodSphere());
        for (const glm::dvec3& center : kCenters)
        {
            AddInstance(sphere, material, center).isMovable = false;
        }
    }

    void SetSun(const glm::dvec3& toLight) { scene.directionalLights[0].direction = -glm::vec3(toLight); }

    // One value for each pixel.
    std::vector<float> RenderMask()
    {
        const std::vector<std::byte> bytes = RenderBytes(SceneDebugView::ShadowVisibility);
        std::vector<float> mask(std::size_t{kSize} * kSize);
        for (std::size_t i = 0; i < mask.size(); ++i)
        {
            std::memcpy(&mask[i], bytes.data() + i * sizeof(glm::vec4), sizeof(float));
        }
        return mask;
    }

    static constexpr std::array<glm::dvec3, 5> kCenters{glm::dvec3(-1.0, 1.0, -4.0), glm::dvec3(4.0, 1.0, -7.0),
                                                        glm::dvec3(-6.0, 1.0, -16.0), glm::dvec3(9.0, 1.0, -40.0),
                                                        glm::dvec3(-20.0, 1.0, -120.0)};
};

glm::dvec3 FromAngles(double angleFromUp, double azimuth)
{
    return {std::sin(angleFromUp) * std::cos(azimuth), std::cos(angleFromUp), std::sin(angleFromUp) * std::sin(azimuth)};
}

// The distance from a ray to a point, or infinity if the point is behind.
double GetDistance(const glm::dvec3& origin, const glm::dvec3& direction, const glm::dvec3& point)
{
    const double along = glm::dot(point - origin, direction);
    return along > 0.0 ? glm::length(point - origin - direction * along) : std::numeric_limits<double>::infinity();
}

struct Errors
{
    std::uint32_t lit = 0;
    std::uint32_t acne = 0;
    std::uint32_t shaded = 0;
    std::uint32_t leaks = 0;
};

// What the ray through a pixel finds first. Without distance, nothing.
struct Hit
{
    double distance = std::numeric_limits<double>::infinity();
    glm::dvec3 position{0.0};
    glm::dvec3 normal{0.0, 1.0, 0.0};
    const glm::dvec3* center = nullptr; // Of the sphere, or nullptr: the ground.
    bool isNearEdge = false; // Of the silhouette of a sphere, which is not in the same pixel with all the levels of detail.
};

Hit Trace(const renderer::CameraProxy& camera, std::uint32_t x, std::uint32_t y)
{
    const glm::dvec3 ray = glm::normalize(
        camera.rotation * glm::dvec3((x + 0.5) / kSize * 2.0 - 1.0, 1.0 - (y + 0.5) / kSize * 2.0, -1.0));
    Hit hit;
    hit.distance = ray.y < -1.0e-6 ? -camera.position.y / ray.y : hit.distance;
    for (const glm::dvec3& center : MaskFixture::kCenters)
    {
        const double closest = GetDistance(camera.position, ray, center);
        const double along = glm::dot(center - camera.position, ray);
        hit.isNearEdge = hit.isNearEdge || std::abs(closest - 1.0) < 0.03 + 6.0 * along / kSize;
        if (closest < 1.0 && along - std::sqrt(1.0 - closest * closest) < hit.distance)
        {
            hit.distance = along - std::sqrt(1.0 - closest * closest);
            hit.normal = camera.position + ray * hit.distance - center;
            hit.center = &center;
        }
    }
    hit.position = camera.position + ray * hit.distance;
    return hit;
}

// Pixels whose visibility has to be 1 or 0, far enough of every edge. Also those of the triangles that
// turn away from the light while the sphere does not: up to 21 degrees in the coarsest one.
Errors Compare(const MaskFixture& f, const std::vector<float>& mask, const glm::dvec3& toLight)
{
    Errors errors;
    for (std::uint32_t y = 0; y < kSize; ++y)
    {
        for (std::uint32_t x = 0; x < kSize; ++x)
        {
            const Hit hit = Trace(*f.scene.camera, x, y);
            if (hit.isNearEdge || hit.distance > 160.0)
            {
                continue;
            }
            // Texels of the cascade, and what a pixel measures there.
            const double texel = hit.distance < 6.5 ? 0.009
                : hit.distance < 19.0               ? 0.026
                : hit.distance < 57.0               ? 0.077
                                                    : 0.226;
            const double margin = 0.03 + 3.0 * texel;
            const double cosine = glm::dot(hit.normal, toLight);
            double clearance = std::numeric_limits<double>::infinity();
            for (const glm::dvec3& center : MaskFixture::kCenters)
            {
                if (&center != hit.center)
                {
                    clearance = std::min(clearance, GetDistance(hit.position, toLight, center) - 1.0);
                }
            }
            const float visibility = mask[std::size_t{y} * kSize + x];
            if (cosine > 0.06 && clearance > margin)
            {
                ++errors.lit;
                errors.acne += visibility < 1.0f ? 1u : 0u;
            }
            else if (clearance < -margin || (hit.center != nullptr && cosine < -0.3))
            {
                ++errors.shaded;
                errors.leaks += visibility > 0.0f ? 1u : 0u;
            }
        }
    }
    return errors;
}

} // namespace

TEST_CASE("Shadow mask: neither acne nor leaks, with levels of detail and the normal of the depth")
{
    RunValidated([](rhi::Device& device) {
        MaskFixture f(device);
        f.scene.camera->position = {0.0, 1.7, 0.0};
        for (const std::int32_t filter : {0, 1, 2})
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            for (const double pitch : {0.0, -0.35})
            {
                f.scene.camera->rotation = glm::angleAxis(pitch, glm::dvec3(1.0, 0.0, 0.0));
                for (const double degrees : {10.0, 48.0, 70.0, 80.0})
                {
                    const glm::dvec3 toLight = FromAngles(glm::radians(degrees), 0.6);
                    f.SetSun(toLight);
                    const Errors errors = Compare(f, f.RenderMask(), toLight);
                    MESSAGE("Filter ", filter, ", light at ", degrees, " degrees: ", errors.acne, " wrong of ", errors.lit, " lit pixels, ",
                            errors.leaks, " wrong of ", errors.shaded, " in the shadow");
                    CHECK(errors.lit > 10000);
                    CHECK(errors.shaded > 100);
                    CHECK(errors.acne == 0);
                    CHECK(errors.leaks == 0);
                }
            }
        }
    });
}

TEST_CASE("Shadow mask: nothing flickers while the camera moves and turns")
{
    RunValidated([](rhi::Device& device) {
        MaskFixture f(device);
        const glm::dvec3 toLight = FromAngles(glm::radians(48.0), 0.6);
        f.SetSun(toLight);
        for (const std::int32_t filter : {0, 1, 2})
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            std::vector<float> previous;
            renderer::CameraProxy previousCamera;
            std::uint64_t compared = 0;
            std::uint32_t edges = 0;
            std::uint32_t flickers = 0;
            for (int frame = 0; frame < 60; ++frame)
            {
                // Fractions of a pixel, as when walking slowly.
                f.scene.camera->position = {0.013 * frame, 6.0 + 0.002 * frame, -0.017 * frame};
                f.scene.camera->rotation = glm::angleAxis(0.0007 * frame, glm::dvec3(0.0, 1.0, 0.0))
                    * glm::angleAxis(-0.3 - 0.0003 * frame, glm::dvec3(1.0, 0.0, 0.0));
                const std::vector<float> mask = f.RenderMask();
                for (std::uint32_t y = 0; !previous.empty() && y < kSize; ++y)
                {
                    for (std::uint32_t x = 0; x < kSize; ++x)
                    {
                        const Hit hit = Trace(*f.scene.camera, x, y);
                        // Not where a pixel sees more ground than what a shadow measures, which an image without antialiasing
                        // cannot show, nor behind the edge of the light, where a triangle may still
                        // look at it, up to the 21 degrees of the coarsest sphere: the shading gives it nothing.
                        const double cosine = glm::dot(hit.normal, toLight);
                        const double footprint =
                            hit.distance * hit.distance / f.scene.camera->position.y * 2.0 / kSize;
                        if (hit.isNearEdge || (hit.center == nullptr ? footprint > 0.5 : cosine < 0.06 && cosine > -0.36))
                        {
                            continue;
                        }
                        // The same point in the previous image: its value has to be among those that surround it there.
                        const glm::dvec3 view = glm::inverse(previousCamera.rotation) * (hit.position - previousCamera.position);
                        const int px = static_cast<int>((view.x / -view.z * 0.5 + 0.5) * kSize);
                        const int py = static_cast<int>((0.5 - view.y / -view.z * 0.5) * kSize);
                        if (px < 1 || py < 1 || px + 1 >= static_cast<int>(kSize) || py + 1 >= static_cast<int>(kSize))
                        {
                            continue;
                        }
                        float low = 1.0f;
                        float high = 0.0f;
                        for (int row = py - 1; row <= py + 1; ++row)
                        {
                            for (int column = px - 1; column <= px + 1; ++column)
                            {
                                const float value = previous[static_cast<std::size_t>(row) * kSize + static_cast<std::size_t>(column)];
                                low = std::min(low, value);
                                high = std::max(high, value);
                            }
                        }
                        const float value = mask[std::size_t{y} * kSize + x];
                        ++compared;
                        edges += high - low > 0.5f ? 1u : 0u;
                        flickers += value < low - 0.1f || value > high + 0.1f ? 1u : 0u;
                    }
                }
                previous = mask;
                previousCamera = *f.scene.camera;
            }
            MESSAGE("Filter ", filter, ": ", flickers, " of ", compared, " pixels are not like the same point one frame before; ", edges,
                    " in the edge of a shadow");
            CHECK(edges > 10000);
            CHECK(flickers == 0);
        }
    });
}

TEST_CASE("Shadow mask: the time of the GPU at 1920x1080")
{
    RunValidated([](rhi::Device& device) {
        constexpr rhi::Extent2D kExtent{1920, 1080};
        RendererFixture f(device, nvrhi::Format::SRGBA8_UNORM, 64, 64);
        f.scene.camera->extent = kExtent;
        // A lens of 28 mm.
        f.scene.camera->projection[1][1] = 2.333f;
        f.scene.camera->projection[0][0] = 2.333f * 9.0f / 16.0f;
        f.scene.directionalLights.resize(1);
        f.scene.directionalLights[0].direction = -glm::vec3(FromAngles(glm::radians(48.0), 0.6));
        f.scene.directionalLights[0].illuminance = 1.0f;
        const AssetId material = f.AddMaterial("Opaque", MaterialBuilder());
        renderer::MeshProxy& ground = f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), material, glm::dvec3(0.0));
        ground.world.m_scale = {400.0, 400.0, 1.0};
        ground.world.m_rotation = glm::angleAxis(-0.5 * std::numbers::pi, glm::dvec3(1.0, 0.0, 0.0));
        ground.isMovable = false;
        const AssetId sphere = f.AddMesh("Sphere", MakeLodSphere());
        // One every 4 m, up to 200 m in every direction.
        for (int row = -50; row <= 50; ++row)
        {
            for (int column = -50; column <= 50; ++column)
            {
                f.AddInstance(sphere, material, {4.0 * column + 2.0, 1.0, 4.0 * row}).isMovable = false;
            }
        }
        const ScopedCVar timings("r.RDG.GpuTimings", true);
        rendercore::RdgGpuTimer timer(device);
        rendercore::RdgExecutor executor(device, f.pool, &timer);
        f.usedExecutor = &executor;
        const auto run = [&](const char* name, double metersPerFrame, bool isMoving) {
            for (std::size_t i = 1; i < f.scene.meshes.size(); ++i)
            {
                f.scene.meshes[i].isMovable = isMoving;
            }
            std::map<std::string, double> sums;
            std::map<std::string, double> peaks;
            std::uint32_t staticMaps = 0;
            std::uint32_t movableMaps = 0;
            constexpr int kWarmUp = 8;
            constexpr int kMeasured = 40;
            for (int i = 0; i < kWarmUp + kMeasured; ++i)
            {
                f.scene.camera->position = {0.0, 1.7, -metersPerFrame * i};
                f.RenderBytes(SceneDebugView::None);
                if (i < kWarmUp)
                {
                    continue;
                }
                staticMaps += f.sceneRenderer->GetStats().staticShadowCascades;
                movableMaps += f.sceneRenderer->GetStats().movableShadowCascades;
                // The culling of the maps has the same names as the one of the image.
                std::map<std::string, double> times;
                for (const rendercore::RdgGroupTiming& group : timer.GetTimings())
                {
                    times[group.name] += static_cast<double>(group.milliseconds);
                    times["total"] += static_cast<double>(group.milliseconds);
                }
                for (const auto& [group, milliseconds] : times)
                {
                    sums[group] += milliseconds / kMeasured;
                    peaks[group] = std::max(peaks[group], milliseconds);
                }
            }
            std::string text;
            for (const char* group : {"ShadowDepth", "ShadowCopy", "ShadowCeiling", "ShadowMask", "InstanceCulling", "Lighting", "total"})
            {
                text += std::string(group) + " " + std::to_string(sums[group]) + " (peak " + std::to_string(peaks[group])
                    + ") ms, ";
            }
            MESSAGE(std::string(name) << ": " << text << staticMaps << " static and " << movableMaps << " movable maps in "
                         << kMeasured << " frames");
            // The times of a portability implementation are approximate, and may be 0: see RdgGpuTimer.
            const bool isTimed = sums["ShadowMask"] > 0.0 || device.GetCaps().isPortabilitySubset;
            CHECK(isTimed);
            return staticMaps + movableMaps;
        };
        for (const auto& [filter, name] :
             {std::pair(0, std::string("Hard")), std::pair(1, std::string("PCF")), std::pair(2, std::string("PCSS"))})
        {
            const ScopedCVar filterCVar("r.Shadows.Filter", filter);
            CHECK(run((name + ", still").c_str(), 0.0, false) == 0);
            CHECK(run((name + ", at 5 m/s and 60 Hz").c_str(), 5.0 / 60.0, false) > 0);
            CHECK(run((name + ", everything moves").c_str(), 5.0 / 60.0, true) >= 160); // The four maps in each frame.
        }
        const ScopedCVar enabled("r.Shadows.Enabled", false);
        run("Without shadows", 0.0, false);
    });
}
