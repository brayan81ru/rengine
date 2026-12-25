// The filtered maps of the environment, read back, against integrals in the CPU; and when they are filtered.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "EquirectImage.h"
#include "SceneFixture.h"

#include "CoreMaterials.h"
#include "Environment/EnvironmentMaps.h"
#include "RendererContext.h"
#include "Resources/GpuFactory.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Formats/DdsHeaderDxt10.h>
#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/Scene/EnvironmentProxy.h>

#include <doctest/doctest.h>

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using rendercore::RdgAccess;
using rendercore::RdgLoad;
using rendercore::RdgPassKind;

namespace
{

constexpr std::uint32_t kFaces = 6;

struct MapsFixture : SceneFixture
{
    explicit MapsFixture(rhi::Device& usedDevice)
        : SceneFixture(usedDevice)
        , bindingSets(usedDevice)
        , context{usedDevice, pipelines, *tables, samplers, bindingSets}
        , resources(renderer::SceneResources::Create(context, materials.registry, *materials.programs, materials.generated))
        , maps(renderer::EnvironmentMaps::Create(context))
    {
        REQUIRE(resources);
        REQUIRE(maps);
        nvrhi::BufferDesc desc;
        desc.byteSize = renderer::EnvironmentMaps::kIrradianceCoefficientCount * sizeof(glm::vec4);
        desc.structStride = sizeof(glm::vec4);
        desc.debugName = "Irradiance copy";
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::CopySource);
        irradianceCopy = renderer::GpuFactory::CreateBuffer(usedDevice, desc);
        REQUIRE(irradianceCopy);
    }

    // The number of passes that the maps declare. mip: copied, with its faces one below another, in specular.
    std::size_t Run(const renderer::EnvironmentProxy* environment, std::uint32_t mip = 0, std::uint32_t size = 256)
    {
        const std::uint32_t side = size >> mip;
        const nvrhi::TextureHandle target =
            CreateTarget({side, side * kFaces}, renderer::EnvironmentMaps::kSpecularFormat);
        std::size_t count = 0;
        std::vector<std::vector<std::byte>> readbacks;
        RunFrame(
            [&] {
                CHECK(resources->Apply(scene.assets));
                scene.assets.Clear();
            },
            [&](rendercore::RenderGraph& frame) {
                bindingSets.BeginFrame();
                const renderer::EnvironmentTextures textures =
                    maps->AddToGraph(frame, environment, resources->GetTextures(), 0.5f, constants);
                count = frame.GetPasses().size();
                const auto copy = frame.ImportTexture("Target", *target);
                const auto coefficients = frame.ImportBuffer("Coefficients", *irradianceCopy);
                frame.AddPass("CopyOut", RdgPassKind::Copy)
                    .Read(textures.specular, RdgAccess::CopyRead)
                    .Read(textures.irradiance, RdgAccess::CopyRead)
                    .Write(copy, RdgAccess::CopyWrite, RdgLoad::Discard)
                    .Write(coefficients, RdgAccess::CopyWrite, RdgLoad::Discard)
                    .Execute([=](const rendercore::RdgPassContext& pass) {
                        nvrhi::ICommandList& list = pass.GetCommandList();
                        for (std::uint32_t face = 0; face < kFaces; ++face)
                        {
                            nvrhi::TextureSlice from;
                            from.mipLevel = mip;
                            from.arraySlice = face;
                            from.width = from.height = side;
                            nvrhi::TextureSlice to;
                            to.y = face * side;
                            to.width = to.height = side;
                            list.copyTexture(&pass.GetTexture(copy), to, &pass.GetTexture(textures.specular), from);
                        }
                        list.copyBuffer(&pass.GetBuffer(coefficients), 0, &pass.GetBuffer(textures.irradiance), 0,
                                        renderer::EnvironmentMaps::kIrradianceCoefficientCount * sizeof(glm::vec4));
                    });
            },
            std::span(&target, 1), readbacks);
        specular = std::move(readbacks[0]);
        specularSide = side;
        return count;
    }

    glm::dvec3 ReadSpecular(std::uint32_t face, std::uint32_t x, std::uint32_t y) const
    {
        std::array<std::uint16_t, 4> halves{};
        const std::size_t texel = (std::size_t{face} * specularSide + y) * specularSide + x;
        std::memcpy(halves.data(), specular.data() + texel * sizeof(halves), sizeof(halves));
        return {glm::unpackHalf1x16(halves[0]), glm::unpackHalf1x16(halves[1]), glm::unpackHalf1x16(halves[2])};
    }

    std::array<glm::vec4, 9> ReadIrradiance()
    {
        rhi::BufferReadback readback(device);
        commands->open();
        REQUIRE(readback.Record(*commands, *irradianceCopy));
        commands->close();
        device.GetNvrhi().executeCommandList(commands);
        readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(device.WaitIdle());
        std::array<glm::vec4, 9> result{};
        REQUIRE(readback.Read(std::as_writable_bytes(std::span(result))));
        return result;
    }

    CoreMaterials materials;
    rendercore::BindingSetCache bindingSets;
    renderer::RendererContext context;
    std::unique_ptr<renderer::SceneResources> resources;
    std::unique_ptr<renderer::EnvironmentMaps> maps;
    nvrhi::BufferHandle irradianceCopy;
    renderer::EnvironmentConstants constants;
    std::vector<std::byte> specular;
    std::uint32_t specularSide = 0;
};

// The direction of a texel, from the table of faces of the specification of Vulkan ("Cube Map Face Selection").
glm::dvec3 GetCubeDirection(std::uint32_t face, double s, double t)
{
    const double sc = s * 2.0 - 1.0;
    const double tc = t * 2.0 - 1.0;
    const std::array<glm::dvec3, kFaces> directions{glm::dvec3(1.0, -tc, -sc), glm::dvec3(-1.0, -tc, sc),
                                                    glm::dvec3(sc, 1.0, tc),   glm::dvec3(sc, -1.0, -tc),
                                                    glm::dvec3(sc, -tc, 1.0),  glm::dvec3(-sc, -tc, -1.0)};
    return glm::normalize(directions[face]);
}

// Smooth, without any symmetry.
glm::dvec3 GetSmoothRadiance(const glm::dvec3& d)
{
    return {1.0 + 0.6 * d.x + 0.3 * d.y * d.z, 1.0 - 0.5 * d.z + 0.4 * d.x * d.y * d.y,
            0.8 + 0.7 * d.y + 0.1 * std::sin(5.0 * d.x)};
}

// What SpecularCS approximates, with many more samples and the exact radiance.
glm::dvec3 FilterSmoothRadiance(const glm::dvec3& n, double roughness)
{
    const glm::dvec3 tangent =
        glm::normalize(glm::cross(std::abs(n.y) < 0.9 ? glm::dvec3(0.0, 1.0, 0.0) : glm::dvec3(1.0, 0.0, 0.0), n));
    const glm::dvec3 bitangent = glm::cross(n, tangent);
    constexpr int kAngles = 64;
    constexpr int kRadii = 512;
    glm::dvec3 sum(0.0);
    double weight = 0.0;
    for (int radius = 0; radius < kRadii; ++radius)
    {
        const double v = (radius + 0.5) / kRadii;
        const double cosTheta2 = (1.0 - v) / (1.0 + (roughness * roughness - 1.0) * v); // Of the microfacet.
        const double z = 2.0 * cosTheta2 - 1.0;
        if (z <= 0.0)
        {
            continue;
        }
        const double side = std::sqrt(1.0 - z * z);
        for (int angle = 0; angle < kAngles; ++angle)
        {
            const double phi = 2.0 * std::numbers::pi * (angle + 0.5) / kAngles;
            sum += z * GetSmoothRadiance(tangent * (side * std::cos(phi)) + bitangent * (side * std::sin(phi)) + n * z);
            weight += z;
        }
    }
    return sum / weight;
}

} // namespace

TEST_CASE("EnvironmentMaps: they are filtered only for another texture or another CVar")
{
    RunValidated([](rhi::Device& device) {
        MapsFixture f(device);
        const EquirectImage image = EquirectImage::Make(64, 32, GetSmoothRadiance);
        renderer::EnvironmentProxy sky;
        sky.intensity = 2.0f;
        CHECK(f.Run(nullptr) == 0);
        CHECK(f.constants.luminance == glm::vec3(0.0f));

        // Without a texture.
        CHECK(f.Run(&sky) == 1);
        CHECK(f.Run(&sky) == 0);
        CHECK(f.constants.luminance == glm::vec3(1.0f)); // intensity * exposure.
        CHECK(f.constants.skyTexture == 0);
        CHECK(f.constants.specularMaxLod == 4.0f);
        const std::array<glm::vec4, 9> uniform = f.ReadIrradiance();
        CHECK(glm::vec3(uniform[0]) == glm::vec3(1.0f));
        CHECK(glm::vec3(uniform[6]) == glm::vec3(0.0f));
        CHECK(f.ReadSpecular(5, 255, 0) == glm::dvec3(1.0));

        const AssetId first = f.AddTexture("First", image.Build());
        const AssetId second = f.AddTexture("Second", image.Build());
        sky.texture = first;
        const std::size_t count = f.Run(&sky);
        CHECK(count > 1);
        CHECK(f.Run(&sky) == 0);
        CHECK(f.constants.skyTexture != 0);

        // The color, the intensity and the rotation filter nothing, nor does being without environment for a while.
        sky.color = glm::vec3(1.0f, 0.5f, 0.0f);
        sky.intensity = 4.0f;
        sky.rotation = std::numbers::pi_v<float> / 2.0f;
        CHECK(f.Run(&sky) == 0);
        CHECK(f.constants.luminance == glm::vec3(2.0f, 1.0f, 0.0f));
        CHECK(f.constants.rotation.y == doctest::Approx(1.0f));
        CHECK(f.Run(nullptr) == 0);
        CHECK(f.Run(&sky) == 0);

        sky.texture = second;
        // A graph that is not executed does not count.
        f.graph.Reset();
        f.maps->AddToGraph(f.graph, &sky, f.resources->GetTextures(), 1.0f, f.constants);
        CHECK(f.graph.GetPasses().size() == count);
        CHECK(f.Run(&sky) == count);
        CHECK(f.Run(&sky) == 0);

        {
            const ScopedCVar samples("r.Environment.SampleCount", std::int32_t{64});
            CHECK(f.Run(&sky) == count);
            CHECK(f.Run(&sky) == 0);
            for (const std::int32_t size : {1, 100, 100000})
            {
                const ScopedCVar specularSize("r.Environment.SpecularSize", size);
                const std::uint32_t used = size == 1 ? 16u : size == 100 ? 64u : 1024u;
                CHECK(f.Run(&sky, 0, used) > 1);
                CHECK(f.Run(&sky, 0, used) == 0);
                CHECK(f.constants.specularMaxLod == std::log2(static_cast<float>(used) / 16.0f));
            }
        }
        CHECK(f.Run(&sky) == count);
    });
}

TEST_CASE("EnvironmentMaps: a texture that cannot be used is no environment, and is logged once")
{
    RunValidated([](rhi::Device& device) {
        MapsFixture f(device);
        core::DdsFileHeader header = TestTexture::Header(core::DxgiFormat::R8G8B8A8Unorm, 4, 4);
        header.m_headerDxt10.m_miscFlag = core::DdsHeaderDxt10::kMiscTextureCube;
        const AssetId cube = f.AddTexture("Cube", TestTexture::Build(header, 6 * 64));
        const auto sink = std::make_shared<MemoryLogSink>();
        const ScopedLogSink scope(sink);
        const auto countErrors = [&] {
            return std::count_if(sink->m_entries.begin(), sink->m_entries.end(),
                                 [](const auto& entry) { return entry.m_level == core::LogLevel::Error; });
        };
        renderer::EnvironmentProxy sky;
        sky.intensity = 1.0f;
        sky.texture = cube;
        for (int frame = 0; frame < 3; ++frame)
        {
            CHECK(f.Run(&sky) == 0);
            CHECK(f.constants.luminance == glm::vec3(0.0f));
        }
        CHECK(countErrors() == 1);
        sky.texture = AssetId{12345}; // Not loaded.
        CHECK(f.Run(&sky) == 0);
        CHECK(f.Run(&sky) == 0);
        CHECK(countErrors() == 2);
    });
}

TEST_CASE("EnvironmentMaps: the irradiance has the harmonics of the integral in the CPU")
{
    RunValidated([](rhi::Device& device) {
        MapsFixture f(device);
        std::mt19937 random(20150825);
        EquirectImage noisy(256, 128);
        // Blocks of 8 x 8 texels, some of them very bright.
        for (std::uint32_t y = 0; y < noisy.height; y += 8)
        {
            for (std::uint32_t x = 0; x < noisy.width; x += 8)
            {
                glm::dvec3 color(0.0);
                for (int channel = 0; channel < 3; ++channel)
                {
                    color[channel] = std::exp2(random() / 4294967296.0 * 8.0);
                }
                for (std::uint32_t i = 0; i < 64; ++i)
                {
                    noisy.At(x + i % 8, y + i / 8) = color;
                }
            }
        }
        const std::array<EquirectImage, 2> images{EquirectImage::Make(256, 128, GetSmoothRadiance), noisy};
        for (std::size_t i = 0; i < images.size(); ++i)
        {
            renderer::EnvironmentProxy sky;
            sky.intensity = 1.0f;
            sky.texture = f.AddTexture("Sky" + std::to_string(i), images[i].Build());
            f.Run(&sky);
            const std::array<glm::vec4, 9> values = f.ReadIrradiance();
            const std::array<glm::dvec3, 9> expected = images[i].ComputeIrradiance();
            double largest = 0.0;
            for (std::size_t harmonic = 0; harmonic < expected.size(); ++harmonic)
            {
                for (int channel = 0; channel < 3; ++channel)
                {
                    const double error =
                        std::abs(values[harmonic][channel] - expected[harmonic][channel]) / expected[0][channel];
                    INFO("harmonic ", harmonic, ": ", values[harmonic][channel], " instead of ",
                         expected[harmonic][channel]);
                    CHECK(error < 0.01);
                    largest = std::max(largest, error);
                }
            }
            MESSAGE("Harmonics of image ", i, ": maximum difference of ", largest, " of the average");
        }
    });
}

TEST_CASE("EnvironmentMaps: each mip of the specular is the environment filtered with the lobe of GGX")
{
    RunValidated([](rhi::Device& device) {
        MapsFixture f(device);
        renderer::EnvironmentProxy sky;
        sky.intensity = 1.0f;
        sky.texture = f.AddTexture("Sky", EquirectImage::Make(512, 256, GetSmoothRadiance).Build());
        for (std::uint32_t mip = 0; mip < 5; ++mip)
        {
            f.Run(&sky, mip);
            const std::uint32_t side = 256u >> mip;
            const double perceptual = 1.0 - std::sqrt(1.0 - mip / 4.0);
            double largest = 0.0;
            for (std::uint32_t face = 0; face < kFaces; ++face)
            {
                for (const std::uint32_t y : {0u, side / 3, side - 1})
                {
                    for (const std::uint32_t x : {0u, side / 4, side - 1})
                    {
                        const glm::dvec3 n = GetCubeDirection(face, (x + 0.5) / side, (y + 0.5) / side);
                        const glm::dvec3 expected =
                            mip == 0 ? GetSmoothRadiance(n) : FilterSmoothRadiance(n, perceptual * perceptual);
                        const glm::dvec3 value = f.ReadSpecular(face, x, y);
                        const glm::dvec3 error = glm::abs(value - expected);
                        largest = std::max({largest, error.r, error.g, error.b});
                    }
                }
            }
            MESSAGE("Mip ", mip, ": maximum difference of ", largest);
            CHECK(largest < 0.01);
        }
    });
}
