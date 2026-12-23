// The translucent surfaces of a SceneRenderer: their light, their order and what they cover.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "LightingFixture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using core::MaterialBlendMode;

namespace
{

// It only emits: its color does not depend on anything.
MaterialBuilder Glow(const glm::vec3& emission, float alpha)
{
    MaterialBuilder builder;
    builder.Blend(alpha < 1.0f ? MaterialBlendMode::Blend : MaterialBlendMode::Opaque)
        .Parameter("BaseColorFactor", {0.0f, 0.0f, 0.0f, alpha})
        .Parameter("EmissiveFactor", {emission.r, emission.g, emission.b})
        .Parameter("MetallicFactor", {0.0f});
    return builder;
}

constexpr double kTolerance = 0.005; // Of 16-bit floats, twice.

bool IsClose(const glm::dvec3& value, const glm::dvec3& expected)
{
    return LightingFixture::RelativeError(value, expected) < kTolerance;
}

} // namespace

TEST_CASE("Translucent: with an alpha of 1, the color of an opaque surface with all the lights")
{
    RunValidated([](rhi::Device& device) {
        // The translucent ones do not cast: with shadows, only the opaque ones would shade each other.
        const ScopedCVar shadows("r.Shadows.Enabled", false);
        constexpr int kCount = 5;
        constexpr std::uint32_t kSize = 320;
        LightingFixture f(device, kSize);
        f.SetExposure(1.0);
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(48));
        std::array<std::vector<AssetId>, 2> materials;
        for (int row = 0; row < kCount; ++row)
        {
            for (int column = 0; column < kCount; ++column)
            {
                for (const MaterialBlendMode mode : {MaterialBlendMode::Opaque, MaterialBlendMode::Blend})
                {
                    const bool isBlend = mode == MaterialBlendMode::Blend;
                    materials[isBlend ? 1 : 0].push_back(f.AddMaterial(
                        (isBlend ? "Blend" : "Opaque") + std::to_string(row * kCount + column),
                        MaterialBuilder()
                            .Blend(mode)
                            .Parameter("BaseColorFactor", {1.0f, static_cast<float>(LightingFixture::FromSrgb(0.6)), 0.0f,
                                                           1.0f})
                            .Parameter("EmissiveFactor", {0.0f, 0.01f, 0.05f})
                            .Parameter("MetallicFactor", {static_cast<float>(LightingFixture::Quantize(row / 4.0))})
                            .Parameter("RoughnessFactor",
                                       {static_cast<float>(LightingFixture::Quantize(0.2 + column * 0.2))})));
                }
                f.AddInstance(sphere, materials[0].back(), {column * 2.0 - 4.0, 4.0 - row * 2.0, -5.5}).world.m_scale =
                    glm::dvec3(0.9);
            }
        }
        f.AddLight({0.4f, 0.7f, 1.0f}, 0.5f);
        f.scene.environment.emplace().intensity = 0.2f;
        for (int i = 0; i < 40; ++i)
        {
            renderer::PunctualLightProxy& light = f.scene.punctualLights.emplace_back();
            light.position = {i % 8 - 3.5, i / 8 * 2.0 - 4.0, -4.0};
            light.intensity = 0.1f;
            light.isCastingShadows = false; // Only its shading is compared.
            light.range = 3.0f;
        }

        f.RenderLight();
        const std::vector<std::byte> opaque = f.bytes;
        CHECK(f.sceneRenderer->GetStats().translucentDraws == 0);
        for (std::size_t i = 0; i < materials[1].size(); ++i)
        {
            f.scene.materials[i] = materials[1][i];
        }
        f.RenderLight();
        const std::vector<std::byte> blend = f.bytes;
        CHECK(f.sceneRenderer->GetStats().translucentDraws == kCount * kCount);

        double largest = 0.0;
        double sum = 0.0;
        std::uint32_t covered = 0;
        for (std::uint32_t y = 0; y < kSize; ++y)
        {
            for (std::uint32_t x = 0; x < kSize; ++x)
            {
                const std::size_t offset = (std::size_t{y} * kSize + x) * sizeof(glm::vec4);
                const auto read = [&](const std::vector<std::byte>& image) {
                    glm::vec4 pixel;
                    std::memcpy(&pixel, image.data() + offset, sizeof(pixel));
                    return glm::dvec3(LightingFixture::FromSrgb(pixel.r), LightingFixture::FromSrgb(pixel.g),
                                      LightingFixture::FromSrgb(pixel.b));
                };
                const double error = LightingFixture::RelativeError(read(blend), read(opaque));
                largest = std::max(largest, error);
                sum += error;
                // The sky is gray and the spheres are not.
                covered += std::abs(read(opaque).r - read(opaque).b) > 0.01 ? 1u : 0u;
            }
        }
        MESSAGE("Relative difference of at most ", largest, ", on average ", sum / (kSize * kSize));
        // The normal of the G-buffer has 16 bits for each axis.
        CHECK(largest < 0.02);
        CHECK(sum / (kSize * kSize) < 0.001);
        CHECK(covered > 10000);
    });
}

TEST_CASE("Translucent: over opaque surfaces and the sky, and hidden by what is in front")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        f.SetExposure(1.0);
        const glm::dvec3 back(0.5, 0.25, 0.0);
        const glm::dvec3 glass(0.0, 0.25, 0.75);
        const double sky = 0.125;
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        // The opaque one in the left half and the other one in the lower half.
        renderer::MeshProxy& wall = f.AddInstance(quad, f.AddMaterial("Wall", Glow(glm::vec3(back), 1.0f)), {-4.0, 0.0, -4.0});
        wall.world.m_scale = glm::dvec3(4.0);
        renderer::MeshProxy& pane = f.AddInstance(quad, f.AddMaterial("Glass", Glow(glm::vec3(glass), 0.25f)), {0.0, -4.0, -3.0});
        pane.world.m_scale = glm::dvec3(4.0);

        for (const double environment : {0.0, sky})
        {
            if (environment > 0.0)
            {
                // Black surfaces of roughness 1 still reflect a bit of it, so they are compared with the sky alone.
                f.scene.environment.emplace().intensity = static_cast<float>(environment);
                f.scene.environment->color = glm::vec3(1.0f, 0.0f, 0.0f);
            }
            f.RenderLight();
            const glm::dvec3 wallOnly = f.At(8, 8);
            const glm::dvec3 nothing = f.At(56, 8);
            const glm::dvec3 overWall = f.At(8, 56);
            const glm::dvec3 overNothing = f.At(56, 56);
            CHECK(IsClose(nothing, {environment, 0.0, 0.0}));
            // The light of the pane alone, with its reflection of the environment, over black.
            CHECK(overWall.b == doctest::Approx(glass.b * 0.25).epsilon(kTolerance));
            CHECK(overNothing.b == doctest::Approx(glass.b * 0.25).epsilon(kTolerance));
            CHECK(overWall.g == doctest::Approx(glass.g * 0.25 + wallOnly.g * 0.75).epsilon(kTolerance));
            // Without subtracting from overWall, which would leave only the rounding of 16-bit floats.
            CHECK(IsClose(overWall, wallOnly * 0.75 + (overNothing - nothing * 0.75)));
        }
        f.scene.environment.reset();

        // Behind the wall, or in the same plane.
        f.scene.meshes[1].world.m_position.z = -5.0;
        f.RenderLight();
        CHECK(IsClose(f.At(8, 50), back));
        CHECK(IsClose(f.At(56, 50), glass * 0.25));
        f.scene.meshes[1].world.m_position.z = -4.0;
        f.RenderLight();
        CHECK(IsClose(f.At(8, 50), glass * 0.25 + back * 0.75));

        const ScopedCVar disabled("r.ForwardPlus.Translucents", false);
        f.RenderLight();
        CHECK(IsClose(f.At(8, 50), back));
        CHECK(f.At(56, 50) == glm::dvec3(0.0));
        CHECK(f.sceneRenderer->GetStats().translucentDraws == 0);
    });
}

TEST_CASE("Translucent: blended from the farthest to the nearest, whatever their order in the scene and in motion")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        f.SetExposure(1.0);
        struct Layer
        {
            glm::dvec3 color;
            double alpha;
            double z;
        };
        std::array<Layer, 4> layers{{{{1.0, 0.0, 0.0}, 0.5, -2.0},
                                     {{0.0, 1.0, 0.0}, 0.25, -3.0},
                                     {{0.0, 0.0, 1.0}, 0.75, -4.0},
                                     {{1.0, 1.0, 1.0}, 0.125, -5.0}}};
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        for (std::size_t i = 0; i < layers.size(); ++i)
        {
            const AssetId material =
                f.AddMaterial("Layer" + std::to_string(i),
                              Glow(glm::vec3(layers[i].color), static_cast<float>(layers[i].alpha)));
            f.AddInstance(quad, material, {0.0, 0.0, layers[i].z}).world.m_scale = glm::dvec3(6.0);
        }
        const auto getExpected = [&] {
            std::array<Layer, 4> sorted = layers;
            std::ranges::sort(sorted, {}, &Layer::z);
            glm::dvec3 color(0.0);
            for (const Layer& layer : sorted)
            {
                color = color * (1.0 - layer.alpha) + layer.color * layer.alpha;
            }
            return color;
        };
        std::array<std::size_t, 4> places{0, 1, 2, 3};
        std::uint32_t wrong = 0;
        do
        {
            for (std::size_t i = 0; i < layers.size(); ++i)
            {
                layers[i].z = -2.0 - static_cast<double>(places[i]);
                f.scene.meshes[i].world.m_position.z = layers[i].z;
            }
            f.RenderLight();
            wrong += IsClose(f.AtCenter(), getExpected()) && IsClose(f.At(3, 60), getExpected()) ? 0u : 1u;
        } while (std::ranges::next_permutation(places).found);
        CHECK(wrong == 0);
    });
}

TEST_CASE("Translucent: the faces from behind go first in a two-sided one, and are not drawn in the others")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        f.SetExposure(1.0);
        const glm::dvec3 color(0.5, 0.25, 0.125);
        constexpr double kAlpha = 0.5;
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(16));
        const AssetId oneSided = f.AddMaterial("OneSided", Glow(glm::vec3(color), 0.5f));
        const AssetId twoSided = f.AddMaterial("TwoSided", Glow(glm::vec3(color), 0.5f).TwoSided());
        f.AddInstance(sphere, oneSided, {0.0, 0.0, -3.0});
        for (const double scale : {1.0, -1.0}) // Mirrored: the front faces turn around.
        {
            f.scene.meshes[0].world.m_scale.x = scale;
            f.scene.materials[0] = oneSided;
            f.RenderLight();
            CHECK(IsClose(f.AtCenter(), color * kAlpha));
            f.scene.materials[0] = twoSided;
            f.RenderLight();
            CHECK(IsClose(f.AtCenter(), color * kAlpha + color * kAlpha * (1.0 - kAlpha)));
        }

        // From inside there are only faces from behind.
        f.scene.meshes[0].world.m_position.z = 0.0;
        f.RenderLight();
        CHECK(IsClose(f.AtCenter(), color * kAlpha));
        f.scene.materials[0] = oneSided;
        f.RenderLight();
        CHECK(f.AtCenter() == glm::dvec3(0.0));

        // The order of the faces: a sphere lit from behind the camera reflects only in its front, so its color is the one of
        // the near faces over that of the far ones, and not the opposite.
        const auto makeLit = [](bool isTwoSided) {
            MaterialBuilder builder;
            builder.Blend(MaterialBlendMode::Blend)
                .Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f, 0.5f})
                .Parameter("MetallicFactor", {0.0f});
            return isTwoSided ? builder.TwoSided() : builder;
        };
        f.scene.meshes[0].world.m_position.z = -3.0;
        f.AddLight({0.0f, 0.0f, 1.0f}, 1.0f);
        f.scene.materials[0] = f.AddMaterial("LitOneSided", makeLit(false));
        f.RenderLight();
        const glm::dvec3 front = f.AtCenter();
        f.scene.materials[0] = f.AddMaterial("LitTwoSided", makeLit(true));
        f.RenderLight();
        const glm::dvec3 both = f.AtCenter();
        f.scene.directionalLights[0].direction = glm::vec3(0.0f, 0.0f, 1.0f); // Now from behind the sphere.
        f.RenderLight();
        CHECK(front.r > 0.1);
        // The far faces look at the camera from inside: also lit from here, and seen through the near ones.
        CHECK(both.r == doctest::Approx(front.r * 1.5).epsilon(0.02));
        CHECK(f.AtCenter() == glm::dvec3(0.0));
    });
}
