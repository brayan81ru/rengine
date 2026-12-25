// Material shaders and a shader base that the renderer does not know: registering them is all that they need.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "LightingFixture.h"
#include "TestMaterialShaders.h"

#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityRHI/Device/DeviceCaps.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using core::MaterialBlendMode;
using renderer::SceneDebugView;

namespace
{

constexpr const char* kFlat = TestMaterialShaders::kFlat;
constexpr const char* kStripes = TestMaterialShaders::kStripes;
constexpr const char* kPlain = TestMaterialShaders::kPlain;

bool IsNear(const glm::dvec3& value, const glm::dvec3& expected, double tolerance = 0.004)
{
    CAPTURE(value.x);
    CAPTURE(value.y);
    CAPTURE(value.z);
    const bool isNear = glm::all(glm::lessThanEqual(glm::abs(value - expected), glm::dvec3(tolerance)));
    CHECK(isNear);
    return isNear;
}

// Quads at a distance of 4, where a meter is 8 of the 64 pixels. An exposure of 1: what is emitted is what is seen.
struct ShadersFixture : LightingFixture
{
    explicit ShadersFixture(rhi::Device& usedDevice, RegisterShaders registerShaders = &TestMaterialShaders::Register)
        : LightingFixture(usedDevice, 64, registerShaders)
        , quad(AddMesh("Quad", MeshSource::Quad()))
    {
        SetExposure(1.0);
        AddLight({0.3f, 0.4f, 1.0f}, 2.0f);
    }

    renderer::MeshProxy& AddQuad(AssetId material, double x, double z = -4.0)
    {
        return AddInstance(quad, material, {x, 0.0, z});
    }

    // Behind everything, on the whole screen.
    void AddBackground(const glm::vec3& color)
    {
        const AssetId material =
            AddMaterial("Background", MaterialBuilder(kFlat).Parameter("Color", {color.r, color.g, color.b}));
        AddQuad(material, 0.0, -6.0).world.m_scale = glm::dvec3(8.0);
    }

    AssetId quad;
};

// A mesh that the build cooked, see Tests/AssetCooker/ClusterMeshWriter.cpp. Empty in builds without the cooker.
std::vector<std::byte> ReadSphere()
{
    std::ifstream file(std::filesystem::path(REALITY_CLUSTER_MESH_DIR) / "Sphere.rmesh", std::ios::binary);
    const std::vector<char> characters((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto bytes = std::as_bytes(std::span(characters));
    return {bytes.begin(), bytes.end()};
}

} // namespace

TEST_CASE("Material shaders: one of another base and one of Core_PBR, in the same frame as Core_PBR")
{
    RunValidated([](rhi::Device& device) {
        const MaterialBuilder pbr = MaterialBuilder().Parameter("BaseColorFactor", {0.8f, 0.2f, 0.1f, 1.0f})
                                        .Parameter("MetallicFactor", {0.0f})
                                        .Parameter("RoughnessFactor", {0.4f});
        glm::dvec3 alone(0.0);
        {
            ShadersFixture f(device, nullptr);
            f.AddQuad(f.AddMaterial("Pbr", pbr), 2.5);
            f.RenderLight();
            alone = f.At(52, 32);
            CHECK(alone.r > 0.05);
        }

        ShadersFixture f(device);
        f.AddQuad(f.AddMaterial("Flat", MaterialBuilder(kFlat).Parameter("Color", {0.2f, 0.4f, 0.6f})), -2.5);
        f.AddQuad(f.AddMaterial("Plain", MaterialBuilder(kPlain).Parameter("Emission", {0.5f, 0.25f, 0.125f})), 0.0);
        f.AddQuad(f.AddMaterial("Pbr", pbr), 2.5);
        f.RenderLight();
        IsNear(f.At(12, 32), {0.2, 0.4, 0.6});
        IsNear(f.At(32, 32), {0.5, 0.25, 0.125});
        CHECK(f.At(52, 32) == alone);
        IsNear(f.At(32, 4), {0.0, 0.0, 0.0}); // No pass lights the background.

        // Also with those that go through the outline, which has pipelines of its own.
        f.scene.meshes[0].isSelected = true;
        f.scene.meshes[1].isSelected = true;
        f.RenderLight();
        IsNear(f.At(12, 32), {0.2, 0.4, 0.6});
        CHECK(f.At(52, 32) == alone);
    });
}

TEST_CASE("Material shaders: the holes of a material shader, from its option, are the same in every pass")
{
    RunValidated([](rhi::Device& device) {
        ShadersFixture f(device);
        f.AddBackground({0.1f, 0.6f, 0.3f});
        const AssetId stripes = f.AddMaterial("Stripes", MaterialBuilder(kStripes)
                                                             .Blend(MaterialBlendMode::Masked)
                                                             .Parameter("Emission", {0.5f, 0.25f, 0.125f}));
        f.AddQuad(stripes, 0.0).isSelected = true;
        f.RenderLight();
        // The quad goes from 24 to 40, with two stripes of 4 pixels and two holes. The outline is off the surface.
        for (std::uint32_t x = 24; x < 40; ++x)
        {
            const bool isHole = (x - 24) % 8 >= 4;
            CAPTURE(x);
            if (!isHole)
            {
                IsNear(f.At(x, 32), {0.5, 0.25, 0.125});
            }
        }
        f.scene.meshes[1].isSelected = false;
        f.RenderLight();
        for (std::uint32_t x = 24; x < 40; ++x)
        {
            CAPTURE(x);
            IsNear(f.At(x, 32), (x - 24) % 8 >= 4 ? glm::dvec3(0.1, 0.6, 0.3) : glm::dvec3(0.5, 0.25, 0.125));
        }
    });
}

TEST_CASE("Material shaders: they blend in Forward+, and those of a base that cannot are opaque")
{
    RunValidated([](rhi::Device& device) {
        const auto log = std::make_shared<MemoryLogSink>();
        ShadersFixture f(device);
        f.AddBackground({0.2f, 0.4f, 0.8f});
        f.AddQuad(f.AddMaterial("Plain", MaterialBuilder(kPlain)
                                             .Blend(MaterialBlendMode::Blend)
                                             .Parameter("Emission", {0.8f, 0.4f, 0.0f})
                                             .Parameter("Opacity", {0.25f})),
                  -2.5);
        f.AddQuad(f.AddMaterial("Flat", MaterialBuilder(kFlat)
                                            .Blend(MaterialBlendMode::Blend)
                                            .Parameter("Color", {1.0f, 0.0f, 0.5f})
                                            .Parameter("Opacity", {0.25f})),
                  2.5);
        {
            const ScopedLogSink scopedLog(log);
            f.RenderLight();
        }
        IsNear(f.At(12, 32), {0.35, 0.4, 0.6});
        IsNear(f.At(52, 32), {1.0, 0.0, 0.5});
        CHECK(std::ranges::count_if(log->m_entries, [](const MemoryLogSink::Entry& entry) {
                  return entry.m_level == core::LogLevel::Warning
                      && entry.m_message.find("cannot blend") != std::string::npos;
              }) == 1);
    });
}

TEST_CASE("Material shaders: the clusters of each one, with mesh shaders and with the index buffer")
{
    if (ReadSphere().empty())
    {
        MESSAGE("Skipped: this build has no cooked meshes (REALITY_BUILD_COOKER)");
        return;
    }
    RunValidated([](rhi::Device& device) {
        for (const bool isMeshShader : {true, false})
        {
            if (isMeshShader && !device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
            {
                MESSAGE("Skipped: the device has no mesh shaders");
                continue;
            }
            CAPTURE(isMeshShader);
            const ScopedCVar backend("r.Meshlets.MeshShaders", isMeshShader);
            ShadersFixture f(device);
            const AssetId sphere = f.AddMesh("Sphere", ReadSphere());
            f.AddBackground({0.1f, 0.6f, 0.3f});
            const auto add = [&](const char* name, const MaterialBuilder& material, double x) {
                const AssetId id = f.AddMaterial(name, material);
                f.AddInstance(sphere, id, {x, 0.0, -4.0}).materialCount = 2; // It has two slots.
                f.scene.materials.push_back(id);
            };
            add("Flat", MaterialBuilder(kFlat).Parameter("Color", {0.2f, 0.4f, 0.6f}), -2.5);
            add("Plain", MaterialBuilder(kPlain).Parameter("Emission", {0.5f, 0.25f, 0.125f}), 0.0);
            add("Holes", MaterialBuilder(kPlain).Blend(MaterialBlendMode::Masked).Parameter("Opacity", {0.0f}), 2.5);
            for (int i = 0; i < 3; ++i) // The counters arrive some frames later.
            {
                f.RenderLight();
            }
            CHECK(f.sceneRenderer->GetStats().culling.clusters > 0);
            CHECK(f.sceneRenderer->GetStats().culling.droppedItems == 0);
            IsNear(f.At(12, 32), {0.2, 0.4, 0.6});
            IsNear(f.At(32, 32), {0.5, 0.25, 0.125});
            IsNear(f.At(52, 32), {0.1, 0.6, 0.3});
        }
    });
}

TEST_CASE("Material shaders: one that cannot be compiled is drawn with the fallback, of the shading model of Core_PBR")
{
    RunValidated([](rhi::Device& device) {
        ShadersFixture f(device, [](core::MaterialShaderRegistry& registry) {
            TestMaterialShaders::Register(registry);
            core::MaterialShaderDesc missing = TestMaterialShaders::MakeFlat();
            missing.m_name = "Test_Missing";
            missing.m_shader = "Test/Missing";
            REQUIRE(registry.AddShader(missing));
        });
        f.AddQuad(f.AddMaterial("Missing", MaterialBuilder("Test_Missing").Blend(MaterialBlendMode::Masked)), 0.0);
        f.RenderLight();
        const glm::dvec3 fallback = f.AtCenter();
        f.scene.materials[0] = AssetId{}; // The default material, which is the same grey.
        f.RenderLight();
        CHECK(fallback.r > 0.05);
        IsNear(fallback, f.AtCenter(), 1e-6);
    });
}

TEST_CASE("Material shaders: 1000 instances are drawn with the pipelines of their master, also when they change")
{
    RunValidated([](rhi::Device& device) {
        ShadersFixture f(device);
        const AssetId master =
            f.AddMaterial("Master", MaterialBuilder(kPlain).Parameter("Emission", {0.5f, 0.25f, 0.125f}));
        f.AddQuad(master, -2.5);
        f.RenderLight();
        IsNear(f.At(12, 32), {0.5, 0.25, 0.125});
        const std::uint32_t draws = f.sceneRenderer->GetStats().draws;
        const auto getPipelines = [&f] {
            const rendercore::PipelineLibraryStats stats = f.pipelines.GetStats();
            CHECK(stats.pendingCount == 0);
            CHECK(stats.failedCount == 0);
            return stats.readyCount;
        };
        const auto pipelines = getPipelines();
        CHECK(pipelines > 0);

        // Behind the first two, so that all of them are drawn and only those are seen.
        std::vector<AssetId> instances;
        for (int i = 0; i < 1000; ++i)
        {
            const float value = static_cast<float>(i % 100) / 100.0f;
            instances.push_back(f.AddMaterial(
                "Instance" + std::to_string(i),
                MaterialBuilder(kPlain).Parent(master).Parameter("Emission", {value, 1.0f - value, 0.25f})));
        }
        f.AddQuad(instances[20], 0.0);
        f.AddQuad(instances[80], 2.5);
        for (const AssetId instance : instances)
        {
            f.AddQuad(instance, 0.0, -5.0);
        }
        f.RenderLight();
        IsNear(f.At(12, 32), {0.5, 0.25, 0.125});
        IsNear(f.At(32, 32), {0.2, 0.8, 0.25});
        IsNear(f.At(52, 32), {0.8, 0.2, 0.25});
        CHECK(getPipelines() == pipelines);
        CHECK(f.sceneRenderer->GetStats().draws == draws); // All in the same batch.
        CHECK(f.sceneRenderer->GetStats().loadedMaterials == 1001);

        f.scene.assets.materialParameters.push_back(
            {instances[20], "Emission", core::MaterialParameterType::Float3, {0.6f, 0.1f, 0.9f, 0.0f}});
        f.RenderLight();
        IsNear(f.At(12, 32), {0.5, 0.25, 0.125});
        IsNear(f.At(32, 32), {0.6, 0.1, 0.9});
        IsNear(f.At(52, 32), {0.8, 0.2, 0.25});
        CHECK(getPipelines() == pipelines);
    });
}

TEST_CASE("Material shaders: a base with custom data is not supported yet")
{
    RunValidated([](rhi::Device& device) {
        SceneFixture f(device);
        core::MaterialShaderRegistry registry;
        core::CoreMaterialShaders::Register(registry);
        core::ShaderBaseDesc base = TestMaterialShaders::MakeFlatBase();
        base.m_hasCustomData = true;
        REQUIRE(registry.AddShaderBase(base));
        registry.Freeze();
        CHECK(renderer::SceneRenderer::Create(device, f.pipelines, *f.tables, f.samplers, registry, f.generated,
                                              nvrhi::Format::SRGBA8_UNORM)
              == nullptr);
    });
}
