// Point and spot lights in the whole SceneRenderer: against the formulas of Filament, and with and without the grid.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "FilamentReference.h"
#include "LightingFixture.h"

#include <RealityRenderCore/RDG/RdgGpuTimer.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace reality;
using namespace reality::renderer;
using core::AssetId;
using core::MaterialBlendMode;

namespace
{

constexpr std::uint32_t kLightCount = 256; // The acceptance of the Ticket 7.6.

double Random(std::mt19937& engine, double low, double high)
{
    return low + (high - low) * (engine() / 4294967296.0);
}

// In front of the camera of the fixture, near a wall at -4 m.
void AddLights(SceneProxy& scene, std::uint32_t count, float range)
{
    std::mt19937 engine(7);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        PunctualLightProxy& light = scene.punctualLights.emplace_back();
        light.position = {Random(engine, -4.0, 4.0), Random(engine, -4.0, 4.0), Random(engine, -3.9, -2.5)};
        light.color = glm::vec3(glm::dvec3(Random(engine, 0.1, 1.0), Random(engine, 0.1, 1.0), Random(engine, 0.1, 1.0)));
        light.intensity = 0.1f;
        light.isCastingShadows = false; // Only its shading is compared.
        light.range = range;
        if (i % 2 == 0)
        {
            light.type = PunctualLightType::Spot;
            light.direction = glm::normalize(glm::vec3(
                glm::dvec3(Random(engine, -1.0, 1.0), Random(engine, -1.0, 1.0), Random(engine, -1.0, -0.1))));
            light.outerAngle = static_cast<float>(Random(engine, 0.3, 1.5));
            light.innerAngle = light.outerAngle * 0.5f;
        }
    }
}

// The luminance over that of a light of 1 lux, from the documentation of PunctualLightProxy.
double GetIlluminance(const PunctualLightProxy& light, const glm::dvec3& position, glm::dvec3& toLight)
{
    toLight = light.position - position;
    const double distance = glm::length(toLight);
    toLight /= distance;
    const double window = std::pow(std::clamp(1.0 - std::pow(distance / light.range, 4.0), 0.0, 1.0), 2.0);
    double cone = 1.0;
    if (light.type == PunctualLightType::Spot)
    {
        const double cosOuter = std::cos(static_cast<double>(light.outerAngle));
        const double cosInner = std::cos(static_cast<double>(light.innerAngle));
        const double cosine = glm::dot(-toLight, glm::dvec3(light.direction));
        cone = std::pow(std::clamp((cosine - cosOuter) / (cosInner - cosOuter), 0.0, 1.0), 2.0);
    }
    return light.intensity * window * cone / std::max(distance * distance, 1.0e-4);
}

} // namespace

TEST_CASE("Punctual lights: 256 of them give the light of Filament, on opaque and translucent surfaces")
{
    RunValidated([](rhi::Device& device) {
        constexpr std::uint32_t kSize = 256;
        LightingFixture f(device, kSize);
        f.SetExposure(1.0);
        const glm::dvec3 baseColor(LightingFixture::FromSrgb(230.0 / 255.0), LightingFixture::FromSrgb(160.0 / 255.0),
                                   LightingFixture::FromSrgb(90.0 / 255.0));
        FilamentReference::Material reference;
        reference.baseColor = baseColor;
        reference.metallic = LightingFixture::Quantize(0.4);
        reference.roughness = LightingFixture::Quantize(0.5);
        const auto makeMaterial = [&](MaterialBlendMode mode) {
            MaterialBuilder builder;
            builder.Blend(mode)
                .Parameter("BaseColorFactor", {static_cast<float>(baseColor.r), static_cast<float>(baseColor.g),
                                               static_cast<float>(baseColor.b), 1.0f})
                .Parameter("MetallicFactor", {static_cast<float>(reference.metallic)})
                .Parameter("RoughnessFactor", {static_cast<float>(reference.roughness)});
            return builder;
        };
        const AssetId opaque = f.AddMaterial("Opaque", makeMaterial(MaterialBlendMode::Opaque));
        const AssetId blend = f.AddMaterial("Blend", makeMaterial(MaterialBlendMode::Blend));
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), opaque, {0.0, 0.0, -4.0}).world.m_scale = glm::dvec3(4.0);
        AddLights(f.scene, kLightCount, 2.5f);

        for (const AssetId material : {opaque, blend})
        {
            f.scene.materials[0] = material;
            f.RenderLight();
            CHECK(f.sceneRenderer->GetStats().punctualLights == kLightCount);
            CHECK(f.sceneRenderer->GetStats().translucentDraws == (material == blend ? 1 : 0));
            double largest = 0.0;
            double brightest = 0.0;
            for (std::uint32_t y = 4; y < kSize; y += 8)
            {
                for (std::uint32_t x = 4; x < kSize; x += 8)
                {
                    const glm::dvec3 position((x + 0.5) / kSize * 8.0 - 4.0, 4.0 - (y + 0.5) / kSize * 8.0, -4.0);
                    const glm::dvec3 n(0.0, 0.0, 1.0);
                    const glm::dvec3 v = -glm::normalize(position);
                    const double roughness = FilamentReference::GetRoughness(reference.roughness);
                    const double dfg = FilamentReference::IntegrateDfg(glm::dot(n, v), roughness * roughness).y;
                    glm::dvec3 expected(0.0);
                    for (const PunctualLightProxy& light : f.scene.punctualLights)
                    {
                        glm::dvec3 toLight;
                        const double illuminance = GetIlluminance(light, position, toLight);
                        if (illuminance > 0.0)
                        {
                            expected += FilamentReference::ShadeMixture(reference, dfg, n, v, toLight)
                                * glm::dvec3(light.color) * illuminance;
                        }
                    }
                    brightest = std::max({brightest, expected.r, expected.g, expected.b});
                    if (std::max({expected.r, expected.g, expected.b}) < 0.99) // Otherwise the output is saturated.
                    {
                        const double error = LightingFixture::RelativeError(f.At(x, y), expected);
                        largest = std::max(largest, error);
                    }
                }
            }
            MESSAGE("Relative error of at most ", largest, "; the brightest pixel is ", brightest);
            CHECK(largest < 0.02);
            CHECK(brightest > 0.1);
        }
    });
}

// The acceptance of the Ticket 9.1. The illuminance that reaches a wall is measured from the image, dividing the
// luminance by what 1 lux gives in the BRDF of Filament, and compared with photometry: E = I * cos / d^2, with the
// intensity from the lumens. How the components get their candelas is of Tests/RealityEngine.
TEST_CASE("Punctual lights: the illuminance measured on a wall is the analytic one")
{
    RunValidated([](rhi::Device& device) {
        constexpr std::uint32_t kSize = 256;
        constexpr double kExposure = 1.0 / 64.0;
        constexpr double kPi = std::numbers::pi;
        constexpr double kFlux = 800.0; // Lumens.
        LightingFixture f(device, kSize);
        f.SetExposure(kExposure);
        FilamentReference::Material reference;
        reference.baseColor = glm::dvec3(1.0);
        reference.metallic = 0.0;
        reference.roughness = 1.0;
        const auto makeMaterial = [&](MaterialBlendMode mode) {
            MaterialBuilder builder;
            builder.Blend(mode)
                .Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f, 1.0f})
                .Parameter("MetallicFactor", {0.0f})
                .Parameter("RoughnessFactor", {1.0f});
            return builder;
        };
        const AssetId opaque = f.AddMaterial("Opaque", makeMaterial(MaterialBlendMode::Opaque));
        const AssetId blend = f.AddMaterial("Blend", makeMaterial(MaterialBlendMode::Blend));
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), opaque, {0.0, 0.0, -4.0}).world.m_scale = glm::dvec3(4.0);

        struct Case
        {
            std::string_view name;
            PunctualLightType type;
            double candelas;
            double height; // Meters from the wall.
        };
        const double cosOuter = std::cos(kPi / 4.0);
        const Case cases[] = {
            {"point, 800 lm at 1 m", PunctualLightType::Point, kFlux / (4.0 * kPi), 1.0},
            {"point, 800 lm at 2 m", PunctualLightType::Point, kFlux / (4.0 * kPi), 2.0},
            {"spot, 800 lm in 45 degrees", PunctualLightType::Spot, kFlux / (2.0 * kPi * (1.0 - cosOuter)), 2.0},
            {"spot, 800 lm not focused", PunctualLightType::Spot, kFlux / kPi, 2.0},
        };
        for (const AssetId material : {opaque, blend})
        {
            f.scene.materials[0] = material;
            for (const Case& test : cases)
            {
                CAPTURE(test.name);
                f.scene.punctualLights.clear();
                PunctualLightProxy& light = f.scene.punctualLights.emplace_back();
                light.type = test.type;
                light.isCastingShadows = false; // Only its shading is compared.
                light.position = {0.0, 0.0, -4.0 + test.height};
                light.direction = glm::vec3(0.0f, 0.0f, -1.0f);
                light.intensity = static_cast<float>(test.candelas);
                light.innerAngle = static_cast<float>(kPi / 6.0);
                light.outerAngle = static_cast<float>(kPi / 4.0);
                f.RenderLight();

                double largest = 0.0;
                double center = 0.0;
                for (std::uint32_t y = 16; y < kSize; y += 16)
                {
                    for (std::uint32_t x = 16; x < kSize; x += 16)
                    {
                        const glm::dvec3 position((x + 0.5) / kSize * 8.0 - 4.0, 4.0 - (y + 0.5) / kSize * 8.0, -4.0);
                        const glm::dvec3 n(0.0, 0.0, 1.0);
                        const glm::dvec3 v = -glm::normalize(position);
                        glm::dvec3 toLight;
                        const double expected = GetIlluminance(light, position, toLight) * toLight.z;
                        const double roughness = FilamentReference::GetRoughness(reference.roughness);
                        const double dfg = FilamentReference::IntegrateDfg(glm::dot(n, v), roughness * roughness).y;
                        const double perLux =
                            FilamentReference::ShadeMixture(reference, dfg, n, v, toLight).g / toLight.z;
                        const double measured = f.At(x, y).g / kExposure / perLux;
                        if (expected < 1.0) // Lux. Out of the cone, or almost: the absolute error.
                        {
                            CHECK(std::abs(measured - expected) < 0.1);
                        }
                        else
                        {
                            largest = std::max(largest, std::abs(measured / expected - 1.0));
                        }
                        if (x == kSize / 2 && y == kSize / 2)
                        {
                            center = measured;
                        }
                    }
                }
                const double nadir = test.candelas / (test.height * test.height);
                MESSAGE(test.name, ": ", center, " lux in the center, ", nadir,
                        " under the light; largest error ", largest);
                CHECK(largest < 0.02);
                CHECK(center == doctest::Approx(nadir).epsilon(0.02));
            }
        }
    });
}

TEST_CASE("Punctual lights: the grid changes no pixel, wherever the camera goes")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device, 256);
        f.SetExposure(1.0);
        const auto material = [&](const char* name, MaterialBlendMode mode, float alpha) {
            return f.AddMaterial(name, MaterialBuilder()
                                           .Blend(mode)
                                           .Parameter("BaseColorFactor", {0.8f, 0.7f, 0.6f, alpha})
                                           .Parameter("MetallicFactor", {0.2f})
                                           .Parameter("RoughnessFactor", {0.4f}));
        };
        const AssetId opaque = material("Opaque", MaterialBlendMode::Opaque, 1.0f);
        const AssetId glass = material("Glass", MaterialBlendMode::Blend, 0.4f);
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(24));
        f.AddInstance(f.AddMesh("Waves", MeshSource::Waves(32)), opaque, {0.0, 0.0, -5.0}).world.m_scale =
            glm::dvec3(6.0);
        for (int i = 0; i < 9; ++i)
        {
            f.AddInstance(sphere, i % 2 == 0 ? glass : opaque, {i % 3 * 2.0 - 2.0, i / 3 * 2.0 - 2.0, -3.0}).world.m_scale =
                glm::dvec3(0.8);
        }
        AddLights(f.scene, kLightCount, 1.5f);

        std::uint32_t lit = 0;
        for (int frame = 0; frame < 12; ++frame)
        {
            CAPTURE(frame);
            // Steps smaller than a tile and larger ones, forwards, to the side and turning.
            f.scene.camera->position = {0.07 * frame, -0.05 * frame, -0.11 * frame};
            f.scene.camera->rotation = glm::angleAxis(0.03 * frame, glm::normalize(glm::dvec3(0.2, 1.0, 0.1)));
            f.RenderLight();
            const std::vector<std::byte> withGrid = f.bytes;
            lit += f.AtCenter().g > 0.0 ? 1u : 0u;
            {
                const ScopedCVar tiles("r.ForwardPlus.TileSize", 16);
                const ScopedCVar slices("r.ForwardPlus.Slices", 64);
                f.RenderLight();
                CHECK(f.bytes == withGrid);
            }
            // One cell with all the lights.
            const ScopedCVar tiles("r.ForwardPlus.TileSize", 256);
            const ScopedCVar slices("r.ForwardPlus.Slices", 1);
            f.RenderLight();
            CHECK(f.bytes == withGrid);
        }
        CHECK(lit == 12);

        // A still camera: the same image in every frame.
        f.RenderLight();
        const std::vector<std::byte> still = f.bytes;
        for (int frame = 0; frame < 5; ++frame)
        {
            f.RenderLight();
            CHECK(f.bytes == still);
        }

        const ScopedCVar disabled("r.ForwardPlus.Lights", false);
        f.RenderLight();
        CHECK(f.AtCenter() == glm::dvec3(0.0));
        CHECK(f.sceneRenderer->GetStats().punctualLights == 0);
    });
}

TEST_CASE("Punctual lights: the time of the GPU with 256 lights and the pixels of 1080p")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device, 1440);
        f.scene.camera->projection[0][0] = f.scene.camera->projection[1][1] = 1.0f;
        const ScopedCVar timings("r.RDG.GpuTimings", true);
        const ScopedCVar merging("r.RDG.MergePasses", false); // The time of each pass, and not of both together.
        rendercore::RdgGpuTimer timer(device);
        rendercore::RdgExecutor executor(device, f.pool, &timer);
        f.usedExecutor = &executor;
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.AddInstance(quad, f.AddMaterial("Opaque", MaterialBuilder()), {0.0, 0.0, -4.0}).world.m_scale = glm::dvec3(4.0);
        const AssetId glass = f.AddMaterial("Glass", MaterialBuilder()
                                                         .Blend(MaterialBlendMode::Blend)
                                                         .Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f, 0.5f}));
        f.AddInstance(quad, glass, {0.0, 0.0, -3.0}).world.m_scale = glm::dvec3(4.0); // The whole image.
        for (const std::uint32_t count : {0u, kLightCount})
        {
            f.scene.punctualLights.clear();
            AddLights(f.scene, count, 1.0f);
            for (int frame = 0; frame < 4; ++frame)
            {
                f.RenderLight();
            }
            std::string text;
            int measured = 0;
            for (const rendercore::RdgGroupTiming& group : timer.GetTimings())
            {
                const std::string_view name(group.name);
                if (name == "LightGrid" || name == "Lighting" || name == "Translucents")
                {
                    text += " " + std::string(name) + " " + std::to_string(group.milliseconds) + " ms;";
                    ++measured;
                }
            }
            MESSAGE(count, " lights:", text);
            CHECK(measured == 3);
        }
    });
}
