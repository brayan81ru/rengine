// The whole SceneRenderer with an environment: furnace test, and where the sky, the reflections and the irradiance are.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "EquirectImage.h"
#include "FilamentReference.h"
#include "LightingFixture.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;

namespace
{

constexpr double kPi = std::numbers::pi;

// A grid of white spheres: the roughness grows with the column and the metal with the row.
constexpr std::uint32_t kGrid = 11;
constexpr std::uint32_t kCell = 64;
constexpr double kGridDistance = 27.5;
constexpr double kGridFocal = 5.0;
constexpr double kGridRadius = 0.45;
constexpr double kBackground = 0.5;
constexpr double kFurnaceLimit = 0.02;

// The ray of a pixel for a camera without rotation.
glm::dvec3 GetRay(double x, double y, double size, double focal)
{
    return glm::normalize(glm::dvec3((x + 0.5) / size * 2.0 - 1.0, 1.0 - (y + 0.5) / size * 2.0, -focal));
}

// Whether a ray from the origin meets a sphere, and its normal there.
bool Intersect(const glm::dvec3& ray, const glm::dvec3& center, double radius, glm::dvec3& normal)
{
    const double middle = glm::dot(ray, center);
    const double inside = radius * radius - (glm::dot(center, center) - middle * middle);
    if (middle <= 0.0 || inside <= 0.0)
    {
        return false;
    }
    normal = glm::normalize(ray * (middle - std::sqrt(inside)) - center);
    return true;
}

void RunFurnace(rhi::Device& device, bool hasTexture)
{
    constexpr std::uint32_t kSize = kGrid * kCell;
    LightingFixture f(device, kSize);
    f.SetExposure(kBackground / 1000.0);
    f.scene.camera->projection[0][0] = f.scene.camera->projection[1][1] = static_cast<float>(kGridFocal);
    renderer::EnvironmentProxy& sky = f.scene.environment.emplace();
    sky.intensity = 1000.0f;
    if (hasTexture)
    {
        sky.texture =
            f.AddTexture("White", EquirectImage::Make(256, 128, [](const glm::dvec3&) { return glm::dvec3(1.0); }).Build());
    }
    const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(64));
    for (std::uint32_t row = 0; row < kGrid; ++row)
    {
        for (std::uint32_t column = 0; column < kGrid; ++column)
        {
            const AssetId material =
                f.AddMaterial("Material" + std::to_string(row * kGrid + column),
                              MaterialBuilder()
                                  .Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f, 1.0f})
                                  .Parameter("MetallicFactor", {static_cast<float>(LightingFixture::Quantize(row / 10.0))})
                                  .Parameter("RoughnessFactor",
                                             {static_cast<float>(LightingFixture::Quantize(column / 10.0))}));
            f.AddInstance(sphere, material, {column - 5.0, 5.0 - row, -kGridDistance}).world.m_scale =
                glm::dvec3(kGridRadius);
        }
    }
    f.RenderLight();

    // Between the spheres.
    const glm::dvec3 background = f.At(0, 0);
    CHECK(LightingFixture::RelativeError(background, glm::dvec3(kBackground)) < 0.002);

    for (std::uint32_t row = 0; row < kGrid; ++row)
    {
        // Every pixel of the row of cells, so also the silhouettes.
        double lowest = 2.0;
        double highest = 0.0;
        for (std::uint32_t y = row * kCell; y < (row + 1) * kCell; ++y)
        {
            for (std::uint32_t x = 0; x < kSize; ++x)
            {
                const glm::dvec3 ratio = f.At(x, y) / background;
                lowest = std::min({lowest, ratio.r, ratio.g, ratio.b});
                highest = std::max({highest, ratio.r, ratio.g, ratio.b});
            }
        }
        // Against evaluateIBL of Filament, in the center and near the silhouette of each sphere.
        double fromFilament = 0.0;
        for (std::uint32_t column = 0; column < kGrid; ++column)
        {
            for (const std::uint32_t offset : {0u, 24u})
            {
                const std::uint32_t x = column * kCell + kCell / 2 + offset;
                const std::uint32_t y = row * kCell + kCell / 2;
                const glm::dvec3 ray = GetRay(x, y, kSize, kGridFocal);
                glm::dvec3 n(0.0);
                REQUIRE(Intersect(ray, {column - 5.0, 5.0 - row, -kGridDistance}, kGridRadius, n));
                const double NoV = glm::dot(n, -ray);
                FilamentReference::Material material;
                material.metallic = LightingFixture::Quantize(row / 10.0);
                material.roughness = LightingFixture::Quantize(column / 10.0);
                const double perceptual = FilamentReference::GetRoughness(material.roughness);
                const glm::dvec2 dfg = FilamentReference::IntegrateDfg(NoV, perceptual * perceptual);
                const glm::dvec3 expected = FilamentReference::ShadeUniformEnvironment(
                    FilamentReference::GetPixel(material, dfg.y), dfg, NoV, 1.0);
                fromFilament =
                    std::max(fromFilament, LightingFixture::RelativeError(f.At(x, y) / background, expected));
            }
        }
        MESSAGE(std::string(hasTexture ? "Texture" : "Color"), ", metal ", row / 10.0, ": from ", lowest, " to ", highest,
                " of the background; maximum difference from Filament ", fromFilament);
        CHECK(fromFilament < 0.01);
        CHECK(highest < 1.0 + kFurnaceLimit);
        // Between a dielectric and a metal, the parameters of Filament are not a mixture of both: the diffuse loses
        // the reflectance of the metal and also its share of metal, so white is not kept by design.
        if (row == 0 || row == kGrid - 1)
        {
            CHECK(lowest > 1.0 - kFurnaceLimit);
        }
    }
    CHECK(f.sceneRenderer->GetStats().draws == kGrid * kGrid);
}

// A small bright spot in an environment that is black. Its center is a corner of texels of MakeSpot.
struct Spot
{
    const char* name;
    double u;
    double v;
    glm::dvec3 direction; // By hand, not from u and v.
};

const std::array<Spot, 4> kSpots{Spot{"-Z", 0.5, 0.5, {0.0, 0.0, -1.0}}, Spot{"+X", 0.75, 0.5, {1.0, 0.0, 0.0}},
                                 Spot{"+Y", 0.5, 0.0, {0.0, 1.0, 0.0}},
                                 // 45 degrees to the left of -Z, 45 above the horizon.
                                 Spot{"-X+Y-Z", 0.375, 0.25, {-0.5, 0.7071067812, -0.5}}};

EquirectImage MakeSpot(const Spot& spot, double radiance)
{
    EquirectImage image(256, 128);
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        for (std::uint32_t x = 0; x < image.width; ++x)
        {
            const bool isInColumns = spot.v == 0.0 || std::abs(x + 0.5 - spot.u * image.width) < 2.5;
            if (isInColumns && std::abs(y + 0.5 - spot.v * image.height) < 2.5)
            {
                image.At(x, y) = glm::dvec3(radiance);
            }
        }
    }
    return image;
}

glm::dvec3 Rotate(const glm::dvec3& direction, double angle)
{
    return glm::angleAxis(angle, glm::dvec3(0.0, 1.0, 0.0)) * direction;
}

double GetAngle(const glm::dvec3& a, const glm::dvec3& b)
{
    return glm::degrees(std::acos(std::clamp(glm::dot(glm::normalize(a), glm::normalize(b)), -1.0, 1.0)));
}

// Any direction at this angle, in degrees, from another one. turn: which of them.
glm::dvec3 Tilt(const glm::dvec3& direction, double angle, double turn)
{
    const glm::dvec3 side = glm::normalize(
        glm::cross(direction, std::abs(direction.y) < 0.9 ? glm::dvec3(0.0, 1.0, 0.0) : glm::dvec3(1.0, 0.0, 0.0)));
    const glm::dvec3 other = glm::cross(side, direction);
    const double radians = glm::radians(angle);
    return direction * std::cos(radians) + (side * std::cos(turn) + other * std::sin(turn)) * std::sin(radians);
}

glm::dquat LookAlong(const glm::dvec3& direction)
{
    return glm::quatLookAt(direction, std::abs(direction.y) < 0.9 ? glm::dvec3(0.0, 1.0, 0.0) : glm::dvec3(0.0, 0.0, 1.0));
}

constexpr std::array<double, 3> kRotations{0.0, kPi / 2.0, -0.6};

} // namespace

TEST_CASE("Environment: white furnace of a single color")
{
    RunValidated([](rhi::Device& device) { RunFurnace(device, false); });
}

TEST_CASE("Environment: white furnace of a texture")
{
    RunValidated([](rhi::Device& device) { RunFurnace(device, true); });
}

TEST_CASE("Environment: there is none without a proxy, and it adds to the lights with its color")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        f.SetExposure(1.0);
        // The left half.
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), f.AddMaterial("White", MaterialBuilder()),
                      {-1.0, 0.0, -1.0});
        f.RenderLight();
        CHECK(f.At(8, 32) == glm::dvec3(0.0));
        CHECK(f.At(56, 32) == glm::dvec3(0.0));

        f.AddLight({0.0f, 0.0f, 1.0f}, 0.5f);
        f.RenderLight();
        const glm::dvec3 lit = f.At(8, 32);
        CHECK(lit.r > 0.05);
        renderer::EnvironmentProxy& sky = f.scene.environment.emplace();
        sky.intensity = 0.5f;
        sky.color = glm::vec3(1.0f, 0.5f, 0.0f);
        f.RenderLight();
        // A white metal reflects all of it.
        CHECK(LightingFixture::RelativeError(f.At(8, 32), lit + glm::dvec3(0.5, 0.25, 0.0)) < 0.005);
        CHECK(LightingFixture::RelativeError(f.At(56, 32), glm::dvec3(0.5, 0.25, 0.0)) < 0.005);
    });
}

TEST_CASE("Environment: the occlusion of the material is applied as in Filament")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        f.SetExposure(1.0);
        f.scene.environment.emplace().intensity = 0.5f;
        const std::array<std::array<std::uint8_t, 4>, 1> texel{{{102, 102, 102, 255}}};
        const AssetId occlusion = f.AddTexture("Occlusion", 1, 1, texel);
        const AssetId mesh = f.AddMesh("Quad", MeshSource::Quad());
        f.AddInstance(mesh, AssetId(), {0.0, 0.0, -1.0});
        for (const double metallic : {0.0, 1.0})
        {
            for (const double roughness : {51.0 / 255.0, 1.0})
            {
                f.scene.materials[0] = f.AddMaterial("Material" + std::to_string(metallic) + std::to_string(roughness),
                                                     MaterialBuilder()
                                                         .Parameter("MetallicFactor", {static_cast<float>(metallic)})
                                                         .Parameter("RoughnessFactor", {static_cast<float>(roughness)})
                                                         .Texture("OcclusionTexture", occlusion));
                f.RenderLight();
                for (const std::uint32_t x : {32u, 63u})
                {
                    const double NoV = -GetRay(x, 32, 64, 1.0).z;
                    FilamentReference::Material material;
                    material.metallic = metallic;
                    material.roughness = roughness;
                    const glm::dvec2 dfg = FilamentReference::IntegrateDfg(NoV, roughness * roughness);
                    const glm::dvec3 expected = 0.5
                        * FilamentReference::ShadeUniformEnvironment(FilamentReference::GetPixel(material, dfg.y), dfg,
                                                                     NoV, 0.4);
                    INFO("metal ", metallic, " roughness ", roughness, ": ", f.At(x, 32).r, " instead of ", expected.r);
                    CHECK(LightingFixture::RelativeError(f.At(x, 32), expected) < 0.01);
                }
            }
        }
    });
}

TEST_CASE("Environment: a bright spot of the texture is seen in its direction, also turned")
{
    RunValidated([](rhi::Device& device) {
        constexpr std::uint32_t kSize = 256;
        LightingFixture f(device, kSize);
        f.SetExposure(1.0);
        renderer::EnvironmentProxy& sky = f.scene.environment.emplace();
        sky.intensity = 0.5f;
        double largest = 0.0;
        for (const Spot& spot : kSpots)
        {
            sky.texture = f.AddTexture(spot.name, MakeSpot(spot, 1.0).Build());
            for (const double rotation : kRotations)
            {
                sky.rotation = static_cast<float>(rotation);
                const glm::dvec3 expected = Rotate(spot.direction, rotation);
                for (const double turn : {0.5, 3.0})
                {
                    // Not in the center of the image, where a mirrored sky would be right too.
                    f.scene.camera->rotation = LookAlong(Tilt(expected, 20.0, turn));
                    f.RenderLight();
                    glm::dvec3 sum(0.0);
                    for (std::uint32_t y = 0; y < kSize; ++y)
                    {
                        for (std::uint32_t x = 0; x < kSize; ++x)
                        {
                            const glm::dvec3 ray = GetRay(x, y, kSize, 1.0);
                            sum += ray * (f.At(x, y).r * std::pow(-ray.z, 3.0)); // Solid angle of the pixel.
                        }
                    }
                    CAPTURE(std::string(spot.name));
                    CAPTURE(rotation);
                    REQUIRE(glm::length(sum) > 0.0);
                    const double angle = GetAngle(f.scene.camera->rotation * sum, expected);
                    CHECK(angle < 0.2);
                    largest = std::max(largest, angle);
                }
            }
        }
        MESSAGE("The sky is at most ", largest, " degrees away");
    });
}

TEST_CASE("Environment: a bright spot of the texture is reflected and lights from its direction, also turned")
{
    RunValidated([](rhi::Device& device) {
        constexpr std::uint32_t kSize = 256;
        constexpr double kDistance = 2.5;
        LightingFixture f(device, kSize);
        f.SetExposure(1.0);
        const auto addMaterial = [&](const char* name, float color, float metallic, float roughness) {
            return f.AddMaterial(name, MaterialBuilder()
                                           .Parameter("BaseColorFactor", {color, color, color, 1.0f})
                                           .Parameter("MetallicFactor", {metallic})
                                           .Parameter("RoughnessFactor", {roughness}));
        };
        const AssetId mirror = addMaterial("Mirror", 1.0f, 1.0f, 0.0f);
        const AssetId white = addMaterial("White", 1.0f, 0.0f, 1.0f);
        const AssetId black = addMaterial("Black", 0.0f, 0.0f, 1.0f);
        f.AddInstance(f.AddMesh("Sphere", MeshSource::Sphere(128)), mirror, glm::dvec3(0.0));
        renderer::EnvironmentProxy& sky = f.scene.environment.emplace();

        // The sphere in the image, the same one from every side.
        struct Sample
        {
            std::uint32_t x;
            std::uint32_t y;
            glm::dvec3 normal; // Of the camera without rotation, as the ray.
            glm::dvec3 ray;
        };
        std::vector<Sample> samples;
        for (std::uint32_t y = 0; y < kSize; ++y)
        {
            for (std::uint32_t x = 0; x < kSize; ++x)
            {
                const glm::dvec3 ray = GetRay(x, y, kSize, 1.0);
                glm::dvec3 n(0.0);
                // Without the silhouette, where a pixel sees many directions.
                if (Intersect(ray, {0.0, 0.0, -kDistance}, 1.0, n) && glm::dot(n, -ray) > 0.1)
                {
                    samples.push_back({x, y, n, ray});
                }
            }
        }
        const auto renderSamples = [&](AssetId material) {
            f.scene.materials[0] = material;
            f.RenderLight();
            std::vector<double> values;
            for (const Sample& sample : samples)
            {
                values.push_back(f.At(sample.x, sample.y).r);
            }
            return values;
        };

        // The diffuse of an irradiance of 1, without the specular, which is the same in both.
        f.scene.camera->position = glm::dvec3(0.0, 0.0, kDistance);
        sky.intensity = 0.5f;
        std::vector<double> uniform = renderSamples(white);
        const std::vector<double> uniformSpecular = renderSamples(black);
        for (std::size_t i = 0; i < uniform.size(); ++i)
        {
            uniform[i] = (uniform[i] - uniformSpecular[i]) / 0.5;
            REQUIRE(uniform[i] > 0.1);
        }

        constexpr double kRadiance = 200.0;
        double largestAngle = 0.0;
        double largestError = 0.0;
        for (const Spot& spot : kSpots)
        {
            const EquirectImage image = MakeSpot(spot, kRadiance);
            sky.texture = f.AddTexture(spot.name, image.Build());
            double flux = 0.0;
            for (std::uint32_t y = 0; y < image.height; ++y)
            {
                for (std::uint32_t x = 0; x < image.width; ++x)
                {
                    flux += image.At(x, y).r * image.GetSolidAngle(y);
                }
            }
            for (const double rotation : kRotations)
            {
                CAPTURE(std::string(spot.name));
                CAPTURE(rotation);
                sky.rotation = static_cast<float>(rotation);
                const glm::dvec3 expected = Rotate(spot.direction, rotation);
                for (const double turn : {0.5, 3.0})
                {
                    const glm::dvec3 toCamera = Tilt(expected, 50.0, turn);
                    f.scene.camera->position = toCamera * kDistance;
                    f.scene.camera->rotation = LookAlong(-toCamera);

                    sky.intensity = static_cast<float>(0.5 / kRadiance);
                    const std::vector<double> reflected = renderSamples(mirror);
                    glm::dvec3 sum(0.0);
                    double brightest = 0.0;
                    for (std::size_t i = 0; i < samples.size(); ++i)
                    {
                        brightest = std::max(brightest, reflected[i]);
                    }
                    for (std::size_t i = 0; i < samples.size(); ++i)
                    {
                        if (reflected[i] > brightest * 0.5)
                        {
                            sum += glm::reflect(samples[i].ray, samples[i].normal);
                        }
                    }
                    REQUIRE(brightest > 0.05);
                    const double angle = GetAngle(f.scene.camera->rotation * sum, expected);
                    CHECK(angle < 1.0);
                    largestAngle = std::max(largestAngle, angle);

                    // The irradiance of a point is known: 3 bands of the cosine lobe.
                    const double highest = flux / kPi * (0.25 + 0.5 + 10.0 / 32.0);
                    sky.intensity = static_cast<float>(0.5 / highest);
                    const std::vector<double> total = renderSamples(white);
                    const std::vector<double> specular = renderSamples(black);
                    double error = 0.0;
                    for (std::size_t i = 0; i < samples.size(); ++i)
                    {
                        const double c = glm::dot(f.scene.camera->rotation * samples[i].normal, expected);
                        const double irradiance =
                            std::max(0.25 + 0.5 * c + 5.0 / 32.0 * (3.0 * c * c - 1.0), 0.0) * flux / kPi / highest;
                        error = std::max(error, std::abs((total[i] - specular[i]) / (0.5 * uniform[i]) - irradiance));
                    }
                    CHECK(error < 0.03);
                    largestError = std::max(largestError, error);
                }
            }
        }
        MESSAGE("The reflection is at most ", largestAngle, " degrees away; the irradiance differs at most ",
                largestError, " of its maximum");
    });
}
