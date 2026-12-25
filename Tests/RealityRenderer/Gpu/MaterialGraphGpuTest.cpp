// Materials whose shader comes inside of them, cooked by the build from Data/MaterialGraphs.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../../RealityRenderCore/Gpu/WorkerBlocker.h"
#include "RendererFixture.h"

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/CurveLut.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityRHI/Device/PipelineCreationBan.h>
#include <RealityRHI/Device/PipelineCreationMonitor.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <thread>
#include <vector>

using namespace reality;
using core::AssetId;
using core::MaterialBlendMode;
using renderer::SceneDebugView;

namespace
{

// Empty in builds without the cooker.
std::vector<std::byte> ReadGraph(const std::string& name)
{
    std::ifstream file(std::filesystem::path(REALITY_MATERIAL_GRAPH_DIR) / "Materials" / (name + ".rmat"),
                       std::ios::binary);
    const std::vector<char> characters((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto bytes = std::as_bytes(std::span(characters));
    return {bytes.begin(), bytes.end()};
}

bool HasGraphs()
{
    const bool hasGraphs = !ReadGraph("Glow").empty();
    if (!hasGraphs)
    {
        MESSAGE("Skipped: this build has no cooked material graphs (REALITY_BUILD_COOKER)");
    }
    return hasGraphs;
}

// A white floor and, over it, a square with the material that is tested, which casts its shadow on it.
struct GraphScene : RendererFixture
{
    static constexpr std::uint32_t kSize = 256;

    explicit GraphScene(rhi::Device& usedDevice, core::ThreadPool* pipelineWorkers = nullptr)
        : RendererFixture(usedDevice, nvrhi::Format::RGBA8_UNORM, kSize, kSize, nullptr, pipelineWorkers)
    {
        scene.camera->ev100 = 15.0f; // Of a sunny day.
        const AssetId quad = AddMesh("Quad", MeshSource::Quad());
        const glm::dquat flat = glm::angleAxis(-glm::half_pi<double>(), glm::dvec3(1.0, 0.0, 0.0));
        renderer::MeshProxy& floor = AddInstance(quad, AddMaterial("White", MaterialBuilder()), {0.0, -2.0, -4.0});
        floor.world.m_rotation = flat;
        floor.world.m_scale = glm::dvec3(8.0);
        renderer::MeshProxy& square = AddInstance(quad, AssetId{}, {0.0, -1.0, -4.0});
        square.world.m_rotation = flat;
        square.world.m_scale = glm::dvec3(1.5);
        renderer::DirectionalLightProxy sun;
        sun.direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.2f));
        sun.illuminance = 100000.0f;
        sun.angularRadius = 0.0047f;
        scene.directionalLights.push_back(sun);
    }

    void SetMaterial(AssetId material) { scene.materials.back() = material; }

    // As AddMaterial, from a file.
    AssetId AddGraph(const std::string& name, const std::vector<std::byte>& file)
    {
        const AssetId id = source.Add({name + ".rmat", core::AssetType::Material, file, 0, {}});
        const auto handle = loader.Load<core::MaterialView>(id);
        loader.Wait(handle);
        REQUIRE(handle.Get() != nullptr);
        scene.assets.loadedMaterials.push_back(handle);
        return id;
    }

    // An instance with a texture in each place, and values that are not the default ones.
    AssetId AddInstanceOf(const std::string& name, const char* shader, AssetId master, MaterialBlendMode mode)
    {
        using Texel = std::array<std::uint8_t, 4>;
        const auto texture = [this](const char* textureName, const Texel& a, const Texel& b) {
            const std::array<Texel, 4> texels{a, b, b, a};
            return AddTexture(textureName, 2, 2, texels);
        };
        const AssetId color = texture("Color", {250, 120, 40, 255}, {40, 90, 220, 60});
        const AssetId data = texture("Data", {200, 90, 30, 255}, {90, 220, 200, 255});
        const AssetId normal = texture("Normal", {128, 128, 255, 255}, {170, 100, 230, 255});
        return AddMaterial(name, MaterialBuilder(shader)
                                     .Blend(mode)
                                     .Parent(master)
                                     .Parameter("BaseColorFactor", {0.9f, 0.8f, 0.7f, 0.9f})
                                     .Parameter("EmissiveFactor", {3000.0f, 2000.0f, 9000.0f})
                                     .Parameter("MetallicFactor", {0.8f})
                                     .Parameter("NormalScale", {0.7f})
                                     .Parameter("OcclusionStrength", {0.6f})
                                     .Parameter("Reflectance", {0.6f})
                                     .Parameter("RoughnessFactor", {0.9f})
                                     .Texture("BaseColorTexture", color)
                                     .Texture("EmissiveTexture", color)
                                     .Texture("MetallicRoughnessTexture", data)
                                     .Texture("NormalTexture", normal)
                                     .Texture("OcclusionTexture", data));
    }

    std::vector<std::byte> Settle(int count = 8)
    {
        for (int i = 1; i < count; ++i)
        {
            RenderBytes(SceneDebugView::None);
        }
        return RenderBytes(SceneDebugView::None);
    }
};

// The largest one of all the channels, in codes.
int GetDifference(const std::vector<std::byte>& a, const std::vector<std::byte>& b)
{
    REQUIRE(a.size() == b.size());
    int difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        difference = std::max(difference, std::abs(std::to_integer<int>(a[i]) - std::to_integer<int>(b[i])));
    }
    return difference;
}

} // namespace

TEST_CASE("Material graphs: a graph that does what Core_PBR does gives its image, with shadow maps and with rays")
{
    if (!HasGraphs())
    {
        return;
    }
    const ScopedCVar enabled("r.RayTracing.Enabled", true);
    RunValidated([](rhi::Device& device) {
        constexpr std::array<const char*, 3> kModes{"Opaque", "Masked", "Blend"};
        for (std::size_t mode = 0; mode < kModes.size(); ++mode)
        {
            const std::string name = std::string("PbrCopy") + kModes[mode];
            const std::string shader = "Materials/" + name + ".rmat";
            const auto blendMode = static_cast<MaterialBlendMode>(mode);
            for (const bool isRayTraced : {false, true})
            {
                if (isRayTraced && !rhi::RayTracingSupport::IsEnabled(device.GetCaps()))
                {
                    MESSAGE("Skipped: no ray tracing on this device");
                    continue;
                }
                CAPTURE(name);
                CAPTURE(isRayTraced);
                const ScopedCVar rays("r.Shadows.RayTraced", isRayTraced);
                GraphScene expected(device);
                expected.SetMaterial(expected.AddInstanceOf(
                    "Instance", "Core_PBR", expected.AddMaterial("Master", MaterialBuilder().Blend(blendMode)), blendMode));
                GraphScene graph(device);
                graph.SetMaterial(graph.AddInstanceOf("Instance", shader.c_str(),
                                                      graph.AddGraph("Materials/" + name, ReadGraph(name)), blendMode));
                const std::vector<std::byte> image = graph.Settle();
                CHECK(graph.sceneRenderer->GetStats().isSunShadowRayTraced == isRayTraced);
                CHECK(graph.pipelines.GetStats().failedCount == 0);
                CHECK(GetDifference(image, expected.Settle()) <= 1);
                // And it is not that nothing was drawn.
                graph.SetMaterial(AssetId{});
                CHECK(GetDifference(image, graph.Settle()) > 16);
            }
        }
    });
}

TEST_CASE("Material graphs: another code is seen at once when its pipelines are ready, and until then the previous one")
{
    if (!HasGraphs())
    {
        return;
    }
    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(1);
        GraphScene f(device, &workers);
        const std::string name = "Materials/PbrCopyOpaque";
        const AssetId master = f.AddGraph(name, ReadGraph("PbrCopyOpaque"));
        const AssetId instance =
            f.AddInstanceOf("Instance", "Materials/PbrCopyOpaque.rmat", master, MaterialBlendMode::Opaque);
        f.SetMaterial(instance);
        f.RenderBytes(SceneDebugView::None);
        f.pipelines.WaitAll();
        const std::vector<std::byte> before = f.Settle();

        const std::uint64_t banned = rhi::PipelineCreationMonitor::GetStats().banned;
        const rhi::PipelineCreationBan ban;
        WorkerBlocker blocker(workers);
        // Its textures leave with it: what is still drawn must keep them.
        f.scene.assets.releasedMaterials = {instance, master};
        f.scene.assets.releasedTextures = {AssetId::FromPath("Color.dds"), AssetId::FromPath("Data.dds"),
                                           AssetId::FromPath("Normal.dds")};
        f.AddGraph(name, ReadGraph("Glow"));
        f.AddMaterial("Instance",
                      MaterialBuilder("Materials/Glow.rmat").Parent(master).Parameter("Glow", {0.9f, 0.1f, 0.5f}));
        for (int frame = 0; frame < 6; ++frame)
        {
            CAPTURE(frame);
            const std::array<std::uint8_t, 4> texel{0, 255, 0, 255};
            f.AddTexture("Other" + std::to_string(frame), 1, 1, std::span(&texel, 1)); // It takes the free indices.
            CHECK(GetDifference(f.RenderBytes(SceneDebugView::None), before) == 0);
        }
        CHECK(f.pipelines.GetStats().pendingCount != 0);

        blocker.Release();
        // WaitAll would create some of them in this thread.
        for (int i = 0; i < 2000 && f.pipelines.GetStats().pendingCount != 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            f.pipelines.Update();
        }
        REQUIRE(f.pipelines.GetStats().pendingCount == 0);
        const std::vector<std::byte> first = f.RenderBytes(SceneDebugView::None);
        CHECK(GetDifference(first, before) > 16);
        CHECK(GetDifference(first, f.Settle()) <= 1); // Nothing of the previous one is left.
        CHECK(f.pipelines.GetStats().failedCount == 0);
        CHECK(rhi::PipelineCreationMonitor::GetStats().banned == banned);
    });
}

// The shader bakes its curves with 64 texels: what CurveLut::Sample gives for the same ones must be its image. The
// graphs are those of Data/MaterialGraphs.
TEST_CASE("Material graphs: curves, gradients and the limit cases of the math nodes give the values of the CPU")
{
    if (!HasGraphs())
    {
        return;
    }
    using Key = core::CurveKey<glm::vec3>;
    core::ParameterCurve<glm::vec3> curve;
    REQUIRE(curve.SetKeys(
        {Key{0.0f, {200.0f, 4000.0f, 1000.0f}, {}, {9000.0f, 0.0f, 0.0f}, core::CurveInterpolation::Cubic},
         Key{0.4f, {6000.0f, 1000.0f, 2000.0f}}, Key{1.0f, {1000.0f, 3000.0f, 7000.0f}}}));
    curve.SetExtrapolation(core::CurveExtrapolation::Repeat, core::CurveExtrapolation::Mirror);
    core::ColorGradient gradient;
    REQUIRE(gradient.m_color.SetKeys({Key{0.0f, {3000.0f, 0.0f, 500.0f}}, Key{1.0f, {0.0f, 5000.0f, 2500.0f}}}));
    REQUIRE(gradient.m_opacity.SetKeys({{0.0f, 0.25f}, {1.0f, 1.0f}}));
    constexpr core::CurveLutDesc kDesc{64, 0.002f};
    const core::CurveLut curveLut = core::CurveLut::Bake(curve, kDesc);
    const core::CurveLut gradientLut = core::CurveLut::Bake(gradient, kDesc);

    RunValidated([&](rhi::Device& device) {
        const auto draw = [&device](const std::string& graph, const char* parameter, std::vector<float> values) {
            GraphScene f(device);
            const std::string name = "Materials/" + graph;
            const AssetId master = f.AddGraph(name, ReadGraph(graph));
            MaterialBuilder instance((name + ".rmat").c_str());
            instance.Parent(master);
            if (values.size() == 1)
            {
                instance.Parameter(parameter, {values[0]});
            }
            else
            {
                instance.Parameter(parameter, {values[0], values[1], values[2]});
            }
            f.SetMaterial(f.AddMaterial("Instance", instance));
            std::vector<std::byte> image = f.Settle();
            CHECK(f.pipelines.GetStats().failedCount == 0);
            return image;
        };
        std::vector<std::byte> previous;
        for (const float time : {-0.3f, 0.21f, 0.77f, 1.6f})
        {
            CAPTURE(time);
            const glm::vec4 color = gradientLut.Sample(time);
            const glm::vec4 value = curveLut.Sample(time);
            const std::vector<std::byte> expected =
                draw("Expected", "Expected",
                     {value.x + color.x * color.w, value.y + color.y * color.w, value.z + color.z * color.w});
            CHECK(GetDifference(draw("CurveProbe", "Time", {time}), expected) <= 1);
            if (!previous.empty())
            {
                CHECK(GetDifference(expected, previous) > 8); // The comparison can tell the values apart.
            }
            previous = expected;
        }
        // Log(0) + 20 and Power(0, 0) = 1; every other case is 0. A NaN in any of them would reach the sum.
        const float total = (std::log(1e-6f) + 20.0f + 1.0f) * 1000.0f;
        CHECK(GetDifference(draw("LimitsProbe", "Zero", {0.0f}), draw("Expected", "Expected", {total, total, total}))
              <= 1);
    });
}
