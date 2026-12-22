// The whole SceneRenderer with light: luminance of each pixel against the formulas of Filament.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "FilamentReference.h"
#include "RendererFixture.h"

#include "Environment/DfgLut.h"
#include "RendererContext.h"
#include "Tonemap/TonemapPass.h"

#include <RealityCore/Math/Exposure.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/Renderer/TonemapMode.h>

#include <doctest/doctest.h>

#include <glm/gtc/packing.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <numbers>
#include <string>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;
using renderer::TonemapMode;

namespace
{

double FromSrgb(double code)
{
    return code <= 0.04045 ? code / 12.92 : std::pow((code + 0.055) / 1.055, 2.4);
}

// The nearest value that an 8-bit channel of the G-buffer has, so that storing it changes nothing: with a roughness of
// 0.1, half a code is 14 % of the luminance.
double Quantize(double value)
{
    return std::round(value * 255.0) / 255.0;
}

float AsFloat(double value)
{
    return static_cast<float>(value);
}

// The light of each pixel, with linear tone mapping.
struct LightingFixture : RendererFixture
{
    explicit LightingFixture(rhi::Device& usedDevice, std::uint32_t size = 64)
        : RendererFixture(usedDevice, nvrhi::Format::RGBA32_FLOAT, size, size)
    {
    }

    void RenderLight(TonemapMode mode = TonemapMode::Linear)
    {
        const ScopedCVar tonemap("r.Tonemap.Mode", static_cast<std::int32_t>(mode));
        bytes = RenderBytes(SceneDebugView::None);
    }

    glm::dvec3 At(std::uint32_t x, std::uint32_t y) const
    {
        glm::vec4 pixel(0.0f);
        std::memcpy(&pixel, bytes.data() + (std::size_t{y} * target->getDesc().width + x) * sizeof(pixel),
                    sizeof(pixel));
        CHECK(pixel.a == 1.0f);
        // This format has no curve of its own, so the shader applied it.
        return {FromSrgb(pixel.r), FromSrgb(pixel.g), FromSrgb(pixel.b)};
    }

    glm::dvec3 AtCenter() const { return At(target->getDesc().width / 2, target->getDesc().height / 2); }

    renderer::DirectionalLightProxy& AddLight(const glm::vec3& toLight, float illuminance)
    {
        renderer::DirectionalLightProxy& light = scene.directionalLights.emplace_back();
        light.direction = -glm::normalize(toLight);
        light.illuminance = illuminance;
        return light;
    }

    void SetExposure(double exposure) { scene.camera->ev100 = AsFloat(std::log2(1.0 / (1.2 * exposure))); }

    std::vector<std::byte> bytes;
};

double RelativeError(const glm::dvec3& value, const glm::dvec3& expected)
{
    double error = 0.0;
    for (int channel = 0; channel < 3; ++channel)
    {
        error = std::max(error, expected[channel] == 0.0 ? std::abs(value[channel])
                                                         : std::abs(value[channel] / expected[channel] - 1.0));
    }
    return error;
}

AssetId AddDielectric(LightingFixture& f, const char* name, const glm::vec3& albedo, const glm::vec3& emission)
{
    return f.AddMaterial(name, MaterialBuilder()
                                   .Parameter("BaseColorFactor", {albedo.r, albedo.g, albedo.b, 1.0f})
                                   .Parameter("EmissiveFactor", {emission.r, emission.g, emission.b})
                                   .Parameter("MetallicFactor", {0.0f})
                                   .Parameter("RoughnessFactor", {1.0f}));
}

} // namespace

TEST_CASE("Lighting: the diffuse has a luminance of illuminance * exposure * albedo / pi")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        const glm::dvec3 albedo(1.0, FromSrgb(188.0 / 255.0), FromSrgb(64.0 / 255.0));
        const AssetId colored = AddDielectric(f, "Colored", glm::vec3(albedo), glm::vec3(0.0f));
        const AssetId black = AddDielectric(f, "Black", glm::vec3(0.0f), glm::vec3(0.0f));
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), colored, {0.0, 0.0, -1.0});
        f.AddLight({0.0f, 0.0f, 1.0f}, 100000.0f);

        // The black one only has the specular, which is the same in both.
        const auto checkDiffuse = [&](const glm::dvec3& expected) {
            for (const std::uint32_t x : {0u, 32u, 63u})
            {
                f.scene.materials[0] = colored;
                f.RenderLight();
                const glm::dvec3 total = f.At(x, 40);
                f.scene.materials[0] = black;
                f.RenderLight();
                CHECK(RelativeError(total - f.At(x, 40), expected) < 0.005); // Of 16-bit floats.
            }
        };
        for (const float ev100 : {15.0f, 16.5f})
        {
            f.scene.camera->ev100 = ev100;
            checkDiffuse(100000.0 * core::Exposure::ToExposure(ev100) * albedo / std::numbers::pi);
        }

        // At 60 degrees, the half; and from behind, nothing.
        f.scene.directionalLights[0].direction = -glm::vec3(std::sqrt(0.75f), 0.0f, 0.5f);
        checkDiffuse(50000.0 * core::Exposure::ToExposure(16.5f) * albedo / std::numbers::pi);
        f.scene.directionalLights[0].direction = glm::vec3(0.0f, 0.0f, 1.0f);
        f.scene.materials[0] = colored;
        f.RenderLight();
        CHECK(f.AtCenter() == glm::dvec3(0.0));
    });
}

TEST_CASE("Lighting: lights and emission add up, and there is nothing where there is no geometry")
{
    RunValidated([](rhi::Device& device) {
        LightingFixture f(device);
        const glm::dvec3 emission(0.125, 0.0, 0.25);
        // The left half.
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()),
                      AddDielectric(f, "Glowing", glm::vec3(1.0f), glm::vec3(emission)), {-1.0, 0.0, -1.0});
        f.SetExposure(1.0);
        const auto render = [&] {
            f.RenderLight();
            CHECK(f.At(56, 32) == glm::dvec3(0.0));
            return f.At(8, 32);
        };
        CHECK(RelativeError(render(), emission) < 0.002);

        renderer::DirectionalLightProxy first = f.AddLight({0.0f, 0.0f, 1.0f}, 0.5f);
        first.color = glm::vec3(1.0f, 0.5f, 0.0f);
        renderer::DirectionalLightProxy second = f.AddLight({0.5f, 0.0f, 1.0f}, 1.0f);
        second.color = glm::vec3(0.0f, 0.5f, 0.25f);
        f.scene.directionalLights = {first, second};
        const glm::dvec3 both = render();
        f.scene.directionalLights = {first};
        const glm::dvec3 withFirst = render();
        f.scene.directionalLights = {second};
        const glm::dvec3 withSecond = render();
        CHECK(withFirst.r > emission.r + 0.1);
        CHECK(withSecond.b > emission.b + 0.05);
        CHECK(RelativeError(both, withFirst + withSecond - emission) < 0.002);

        // More than what fits in 16 bits is not an infinity, that filtering would turn into NaN.
        f.scene.directionalLights[0].illuminance = 1.0e30f;
        f.scene.directionalLights[0].color = glm::vec3(1.0f);
        f.scene.camera->ev100 = -20.0f;
        for (const TonemapMode mode : {TonemapMode::Linear, TonemapMode::PbrNeutral})
        {
            f.RenderLight(mode);
            CHECK(f.At(8, 32).r > 0.99);
            CHECK(f.At(8, 32).g > 0.99);
            CHECK(f.At(8, 32).b > 0.99);
            CHECK(f.At(56, 32) == glm::dvec3(0.0));
        }
    });
}

TEST_CASE("Lighting: a grid of roughness and metal has the luminance of Filament")
{
    RunValidated([](rhi::Device& device) {
        constexpr int kCount = 11;
        constexpr int kCellSize = 64;
        LightingFixture f(device, kCount * kCellSize);
        constexpr double kDistance = 27.5;
        constexpr double kFocal = 5.0; // The grid fills the image.
        constexpr double kRadius = 0.45;
        f.scene.camera->projection[0][0] = f.scene.camera->projection[1][1] = AsFloat(kFocal);

        const glm::dvec3 baseColor(FromSrgb(230.0 / 255.0), FromSrgb(160.0 / 255.0), FromSrgb(90.0 / 255.0));
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(64));
        for (int row = 0; row < kCount; ++row)
        {
            for (int column = 0; column < kCount; ++column)
            {
                const AssetId material = f.AddMaterial(
                    "Material" + std::to_string(row * kCount + column),
                    MaterialBuilder()
                        .Parameter("BaseColorFactor", {AsFloat(baseColor.r), AsFloat(baseColor.g), AsFloat(baseColor.b),
                                                       1.0f})
                        .Parameter("MetallicFactor", {AsFloat(Quantize(row / 10.0))})
                        .Parameter("RoughnessFactor", {AsFloat(Quantize(column / 10.0))}));
                f.AddInstance(sphere, material, {column - 5.0, 5.0 - row, -kDistance}).world.m_scale =
                    glm::dvec3(kRadius);
            }
        }

        // The materials do not have it: 0.5, which 8 bits round up or down depending on the GPU.
        f.bytes = f.RenderBytes(SceneDebugView::Reflectance);
        float reflectance = 0.0f;
        std::memcpy(&reflectance, f.bytes.data() + (std::size_t{32} * kCount * kCellSize + 32) * sizeof(glm::vec4),
                    sizeof(reflectance));
        CHECK(std::abs(reflectance - 0.5f) < 0.003f);

        struct Sample
        {
            std::uint32_t x = 0;
            std::uint32_t y = 0;
            glm::dvec3 expected{0.0};
        };
        f.SetExposure(1.0);
        renderer::DirectionalLightProxy& light = f.AddLight({0.0f, 0.0f, 1.0f}, 1.0f);
        // From nearly behind the camera, where the smooth ones reflect it, to nearly parallel to the surface; the last
        // one is the Sun.
        const std::array<glm::dvec2, 5> anglesAndRadii{glm::dvec2(4.0, 0.0), glm::dvec2(30.0, 0.0),
                                                       glm::dvec2(60.0, 0.0), glm::dvec2(80.0, 0.0),
                                                       glm::dvec2(4.0, 0.2725)};
        for (const glm::dvec2& angleAndRadius : anglesAndRadii)
        {
            const double angle = glm::radians(angleAndRadius.x);
            const double angularRadius = glm::radians(angleAndRadius.y);
            const glm::dvec3 toLight(std::sin(angle) * 0.6, std::sin(angle) * 0.8, std::cos(angle));
            light.direction = -glm::vec3(toLight);
            light.angularRadius = AsFloat(angularRadius);

            std::vector<Sample> samples;
            double brightest = 0.0;
            for (int row = 0; row < kCount; ++row)
            {
                for (int column = 0; column < kCount; ++column)
                {
                    // The pixel at the lower right of the center, and where its ray meets the sphere.
                    Sample& sample = samples.emplace_back();
                    sample.x = static_cast<std::uint32_t>(column * kCellSize + kCellSize / 2);
                    sample.y = static_cast<std::uint32_t>(row * kCellSize + kCellSize / 2);
                    const double size = kCount * kCellSize;
                    const glm::dvec3 ray = glm::normalize(glm::dvec3((sample.x + 0.5) / size * 2.0 - 1.0,
                                                                     1.0 - (sample.y + 0.5) / size * 2.0, -kFocal));
                    const glm::dvec3 center(column - 5.0, 5.0 - row, -kDistance);
                    const double middle = glm::dot(ray, center);
                    const double depth =
                        std::sqrt(kRadius * kRadius - (glm::dot(center, center) - middle * middle));
                    const glm::dvec3 n = glm::normalize(ray * (middle - depth) - center);
                    const glm::dvec3 v = -ray;

                    FilamentReference::Material material;
                    material.baseColor = baseColor;
                    material.metallic = Quantize(row / 10.0);
                    material.roughness = Quantize(column / 10.0);
                    material.reflectance = reflectance;
                    const double perceptualRoughness = FilamentReference::GetRoughness(material.roughness);
                    const double dfg =
                        FilamentReference::IntegrateDfg(glm::dot(n, v), perceptualRoughness * perceptualRoughness).y;
                    const FilamentReference::Pixel pixel = FilamentReference::GetPixel(material, dfg);
                    const glm::dvec3 nearest = angularRadius > 0.0
                        ? FilamentReference::SampleSunAreaLight(toLight, angularRadius, n, v)
                        : toLight;
                    sample.expected = FilamentReference::Shade(pixel, n, v, toLight).diffuse
                        + FilamentReference::Shade(pixel, n, v, nearest).specular;
                    brightest = std::max({brightest, sample.expected.r, sample.expected.g, sample.expected.b});
                }
            }

            // Each one with an exposure of its own would not test more: 16-bit floats have the same precision.
            const double illuminance = 0.9 / brightest;
            light.illuminance = AsFloat(illuminance);
            f.RenderLight();
            double largest = 0.0;
            double sum = 0.0;
            for (const Sample& sample : samples)
            {
                const glm::dvec3 value = f.At(sample.x, sample.y);
                const glm::dvec3 expected = sample.expected * illuminance;
                const double error = RelativeError(value, expected);
                largest = std::max(largest, error);
                sum += error;
                INFO("light at ", angleAndRadius.x, " degrees, pixel ", sample.x, " ", sample.y, ": ", value.r, " ",
                     value.g, " ", value.b, " instead of ", expected.r, " ", expected.g, " ", expected.b);
                CHECK(error < 0.02);
            }
            MESSAGE("Light at ", angleAndRadius.x, " degrees with a radius of ", angleAndRadius.y,
                    ": relative error of at most ", largest, ", on average ",
                    sum / static_cast<double>(samples.size()));
        }
        CHECK(f.sceneRenderer->GetStats().draws == kCount * kCount);
    });
}

TEST_CASE("Tonemap: each mode has its curve, and the hardware or the shader applies the one of sRGB")
{
    RunValidated([](rhi::Device& device) {
        constexpr std::uint32_t kSize = 64;
        for (const nvrhi::Format format : {nvrhi::Format::SRGBA8_UNORM, nvrhi::Format::RGBA8_UNORM})
        {
            SceneFixture f(device);
            rendercore::BindingSetCache bindingSets(device);
            const renderer::RendererContext context{device, f.pipelines, *f.tables, f.samplers, bindingSets};
            const auto pass = renderer::TonemapPass::Create(context, format);
            REQUIRE(pass);

            // Colors from 0 to 64, with several saturations.
            std::vector<glm::vec4> colors;
            for (std::uint32_t i = 0; i < kSize * kSize; ++i)
            {
                const float value = i % kSize == 0 ? 0.0f : std::exp2(static_cast<float>(i % kSize) / 4.0f - 9.75f);
                const float other = value * static_cast<float>(i / kSize) / static_cast<float>(kSize - 1);
                colors.emplace_back(i % 2 == 0 ? value : other, (value + other) * 0.5f, i % 2 == 0 ? other : value,
                                    1.0f);
            }
            nvrhi::TextureDesc desc;
            desc.width = desc.height = kSize;
            desc.format = nvrhi::Format::RGBA32_FLOAT;
            desc.debugName = "Colors";
            desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
            const nvrhi::TextureHandle source = device.GetNvrhi().createTexture(desc);
            const nvrhi::TextureHandle target = f.CreateTarget({kSize, kSize}, format);
            for (const TonemapMode mode : {TonemapMode::Linear, TonemapMode::PbrNeutral})
            {
                std::vector<std::vector<std::byte>> readbacks;
                f.RunFrame({},
                           [&](rendercore::RenderGraph& graph) {
                               bindingSets.BeginFrame();
                               const rendercore::RdgTextureId id = graph.ImportTexture("Colors", *source);
                               graph.AddPass("Upload", rendercore::RdgPassKind::Copy)
                                   .Write(id, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard)
                                   .Execute([&, id](const rendercore::RdgPassContext& passContext) {
                                       passContext.GetCommandList().writeTexture(
                                           &passContext.GetTexture(id), 0, 0, colors.data(),
                                           kSize * sizeof(glm::vec4));
                                   });
                               pass->AddPass(graph, id, mode, graph.ImportTexture("Target", *target));
                           },
                           std::span(&target, 1), readbacks);
                const Image image{kSize, kSize, std::move(readbacks[0])};
                std::uint32_t wrong = 0;
                for (std::uint32_t i = 0; i < kSize * kSize; ++i)
                {
                    glm::dvec3 color(colors[i]);
                    color = mode == TonemapMode::PbrNeutral ? FilamentReference::PbrNeutral(color) : color;
                    Image::Pixel expected{0, 0, 0, 255};
                    for (int channel = 0; channel < 3; ++channel)
                    {
                        const double linear = std::clamp(color[channel], 0.0, 1.0);
                        const double code =
                            linear <= 0.0031308 ? linear * 12.92 : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
                        expected[static_cast<std::size_t>(channel)] = static_cast<int>(std::lround(code * 255.0));
                    }
                    wrong += Image::IsClose(image.At(i % kSize, i / kSize), expected) ? 0u : 1u;
                }
                CAPTURE(nvrhi::getFormatInfo(format).name);
                CAPTURE(static_cast<int>(mode));
                CHECK(wrong == 0);
            }
        }
    });
}
