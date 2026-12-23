// The grid of lights on its own: which bits it has, against the lights that reach each point.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "SceneFixture.h"

#include "ForwardPlus/LightGrid.h"
#include "ForwardPlus/LightGridLayout.h"
#include "ForwardPlus/LightGridSettings.h"
#include "ForwardPlus/PunctualLightDistance.h"
#include "RendererContext.h"
#include "Resources/GpuFactory.h"

#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <ShaderLayouts/Test/LightGridTest.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <random>
#include <span>
#include <vector>

using namespace reality;
using namespace reality::renderer;

namespace
{

struct LightGridCase
{
    glm::uvec2 pixel{0};
    float viewDistance = 0.0f;
    std::uint32_t reserved0 = 0;
};

static_assert(shaderlayout::Test::LightGridTest::LightGridCase::Matches<LightGridCase>());

class Random
{
public:
    double Next(double low = 0.0, double high = 1.0) { return low + (high - low) * (m_engine() / 4294967296.0); }

    glm::dvec3 NextDirection()
    {
        const double z = Next(-1.0, 1.0);
        const double phi = Next(0.0, 2.0 * std::numbers::pi);
        const double r = std::sqrt(1.0 - z * z);
        return {r * std::cos(phi), r * std::sin(phi), z};
    }

private:
    std::mt19937 m_engine{2017};
};

nvrhi::BufferHandle CreateBuffer(rhi::Device& device, std::size_t size, std::size_t stride, bool isWritten)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.structStride = static_cast<std::uint32_t>(stride);
    desc.canHaveUAVs = isWritten;
    desc.debugName = "Test buffer";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    return GpuFactory::CreateBuffer(device, desc);
}

template <class T>
std::vector<T> ReadBuffer(rhi::Device& device, nvrhi::IBuffer& buffer, std::size_t count)
{
    const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
    rhi::BufferReadback readback(device);
    commands->open();
    REQUIRE(readback.Record(*commands, buffer, nvrhi::BufferRange(0, count * sizeof(T))));
    commands->close();
    device.GetNvrhi().executeCommandList(commands);
    readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
    REQUIRE(device.WaitIdle());
    std::vector<T> result(count);
    REQUIRE(readback.Read(std::as_writable_bytes(std::span(result))));
    return result;
}

} // namespace

TEST_CASE("Light grid: every light that reaches a point is in its cell, and few of the others")
{
    RunValidated([](rhi::Device& device) {
        constexpr rhi::Extent2D kExtent{611, 347}; // Not whole tiles.
        SceneFixture f(device);
        rendercore::BindingSetCache bindingSets(device);
        const RendererContext context{device, f.pipelines, *f.tables, f.samplers, bindingSets};
        const auto grid = LightGrid::Create(context);
        REQUIRE(grid);

        CameraProxy& camera = *f.scene.camera;
        camera.position = {1.0e5, 30.0, -1.0e5};
        camera.rotation = glm::angleAxis(0.7, glm::dvec3(0.0, 1.0, 0.0)) * glm::angleAxis(-0.4, glm::dvec3(1.0, 0.0, 0.0));
        camera.projection[1][1] = static_cast<float>(kExtent.width) / static_cast<float>(kExtent.height);
        camera.projection[2][0] = 0.15f;
        camera.projection[2][1] = -0.1f;
        camera.extent = kExtent;

        Random random;
        for (int i = 0; i < 700; ++i)
        {
            PunctualLightProxy& light = f.scene.punctualLights.emplace_back();
            const double distance = 0.2 * std::pow(5000.0, random.Next());
            light.position = camera.position
                + camera.rotation * (glm::dvec3(random.Next(-1.2, 1.2), random.Next(-0.8, 0.8), -1.0) * distance);
            light.intensity = 1.0f;
            light.isCastingShadows = false; // Only its shading is compared.
            light.range = static_cast<float>(distance * random.Next(0.05, 0.5));
            if (i % 2 == 0)
            {
                light.type = PunctualLightType::Spot;
                light.direction = glm::vec3(random.NextDirection());
                // Up to a half space.
                light.outerAngle = static_cast<float>(random.Next(0.05, std::numbers::pi / 2.0));
                light.innerAngle = light.outerAngle * static_cast<float>(random.Next());
            }
        }

        // How many lights are tested for each one that reaches a point, up to maxDistance: beyond it there is only one
        // slice. The limits are a bit over what was measured, to notice if the tests of the shader get worse.
        struct GridCase
        {
            LightGridSettings settings;
            double maxTestsPerLight;
        };
        for (const auto& [settings, maxTestsPerLight] :
             {GridCase{{}, 5.0}, GridCase{{true, 16, 64, 50.0f}, 2.0}, GridCase{{true, 256, 1, 500.0f}, 1.0e9}})
        {
            CAPTURE(settings.tileSize);
            RelativeScene relative;
            REQUIRE(relative.Build(f.scene));
            const RelativeCamera& relativeCamera = relative.GetCamera();
            PunctualLightList list;
            list.Build(f.scene, relativeCamera, PunctualLightDistance{}, {});
            const std::span<const PunctualLightData> lights = list.GetLights();
            REQUIRE(lights.size() > 256);
            const LightGridConstants constants = LightGridLayout::MakeConstants(
                relativeCamera, camera.nearPlane, kExtent, settings, static_cast<std::uint32_t>(lights.size()));
            const std::uint32_t wordCount = LightGridLayout::GetWordCount(constants);
            const nvrhi::BufferHandle output =
                CreateBuffer(device, std::size_t{wordCount} * sizeof(std::uint32_t), sizeof(std::uint32_t), false);
            REQUIRE(output);

            std::vector<std::vector<std::byte>> readbacks;
            f.RunFrame({},
                       [&](rendercore::RenderGraph& graph) {
                           bindingSets.BeginFrame();
                           const LightGridView view = grid->AddPasses(graph, f.scene, relativeCamera, camera.nearPlane,
                                                                      kExtent, settings);
                           REQUIRE(view.IsValid());
                           const rendercore::RdgBufferId copy = graph.ImportBuffer("Copy", *output);
                           graph.AddPass("CopyCells", rendercore::RdgPassKind::Copy)
                               .Read(view.cells, rendercore::RdgAccess::CopyRead)
                               .Write(copy, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard)
                               .Execute([&, view, copy](const rendercore::RdgPassContext& pass) {
                                   pass.GetCommandList().copyBuffer(&pass.GetBuffer(copy), 0,
                                                                    &pass.GetBuffer(view.cells), 0,
                                                                    std::uint64_t{wordCount} * sizeof(std::uint32_t));
                               });
                       },
                       {}, readbacks);
            CHECK(grid->GetLightCount() == lights.size());
            const std::vector<std::uint32_t> cells = ReadBuffer<std::uint32_t>(device, *output, wordCount);

            const glm::dmat3 toRelative = glm::transpose(glm::dmat3(glm::mat3(relativeCamera.view)));
            std::uint32_t missing = 0;
            std::uint32_t reached = 0;
            std::uint64_t listedInRange = 0;
            std::uint64_t reachedInRange = 0;
            constexpr int kPointCount = 100000;
            for (int i = 0; i < kPointCount; ++i)
            {
                // Half of them near a light, where there is something to miss.
                glm::dvec3 view;
                if (i % 2 == 0)
                {
                    const PunctualLightData& light = lights[static_cast<std::size_t>(i / 2) % lights.size()];
                    const glm::dvec3 point =
                        glm::dvec3(light.position) + random.NextDirection() * (random.Next(0.0, 0.999) * light.range);
                    view = glm::transpose(toRelative) * point;
                }
                else
                {
                    const double distance = camera.nearPlane * std::pow(20000.0, random.Next());
                    view = {(random.Next(-1.0, 1.0) + constants.clipToView.z) * constants.clipToView.x * distance,
                            (random.Next(-1.0, 1.0) + constants.clipToView.w) * constants.clipToView.y * distance,
                            -distance};
                }
                const glm::dvec4 clip = glm::dmat4(camera.projection) * glm::dvec4(view, 1.0);
                const glm::dvec2 ndc = glm::dvec2(clip) / clip.w;
                if (-view.z < camera.nearPlane || std::abs(ndc.x) >= 1.0 || std::abs(ndc.y) >= 1.0)
                {
                    continue;
                }
                const glm::uvec2 pixel((ndc.x * 0.5 + 0.5) * kExtent.width, (0.5 - ndc.y * 0.5) * kExtent.height);
                const glm::uvec3 cell = LightGridLayout::GetCell(constants, pixel, static_cast<float>(-view.z));
                const std::size_t first =
                    ((std::size_t{cell.z} * constants.gridSize.y + cell.y) * constants.gridSize.x + cell.x)
                    * constants.wordsPerCell;
                const glm::dvec3 point = toRelative * view;
                for (std::size_t light = 0; light < lights.size(); ++light)
                {
                    const PunctualLightData& data = lights[light];
                    const glm::dvec3 toPoint = point - glm::dvec3(data.position);
                    const double distance = glm::length(toPoint);
                    const bool isReached = distance < data.range * 0.9999
                        && glm::dot(toPoint, glm::dvec3(data.direction)) / distance * data.angleScale + data.angleOffset
                            > 1.0e-4;
                    const bool isListed = ((cells[first + light / 32] >> (light % 32)) & 1u) != 0;
                    reached += isReached ? 1u : 0u;
                    missing += isReached && !isListed ? 1u : 0u;
                    if (-view.z < settings.maxDistance)
                    {
                        listedInRange += isListed ? 1u : 0u;
                        reachedInRange += isReached ? 1u : 0u;
                    }
                }
            }
            CHECK(missing == 0);
            CHECK(reached > 50000);
            // Bits past the last light would read out of the buffer.
            std::uint32_t outside = 0;
            for (std::size_t word = constants.wordsPerCell - 1; word < cells.size(); word += constants.wordsPerCell)
            {
                outside += lights.size() % 32 != 0 && (cells[word] >> (lights.size() % 32)) != 0 ? 1u : 0u;
            }
            CHECK(outside == 0);
            std::uint64_t bits = 0;
            for (const std::uint32_t word : cells)
            {
                bits += static_cast<std::uint64_t>(std::popcount(word));
            }
            const double perCell = static_cast<double>(bits) * constants.wordsPerCell / static_cast<double>(cells.size());
            REQUIRE(reachedInRange > 0);
            const double testsPerLight = static_cast<double>(listedInRange) / static_cast<double>(reachedInRange);
            MESSAGE("Tiles of ", settings.tileSize, " and ", settings.sliceCount, " slices: ", perCell, " of ",
                    lights.size(), " lights in each cell; ", testsPerLight, " tests for each light that reaches a point");
            CHECK(testsPerLight < maxTestsPerLight);
        }
    });
}

TEST_CASE("Light grid: the shader and the CPU find the same cell")
{
    RunValidated([](rhi::Device& device) {
        const rendercore::ShaderDirectory directory(REALITY_SHADER_OUTPUT_DIR);
        rendercore::ShaderLibrary shaders(device, directory);
        rendercore::PipelineLibrary pipelines(device, shaders);
        RelativeCamera camera;
        camera.projection[2][3] = -1.0f;
        const LightGridConstants grid = LightGridLayout::MakeConstants(camera, 0.1f, {1920, 1080}, {}, 300);

        Random random;
        std::vector<LightGridCase> cases;
        for (int i = 0; i < 50000; ++i)
        {
            LightGridCase& test = cases.emplace_back();
            test.pixel = {static_cast<std::uint32_t>(random.Next(0.0, 1920.0)),
                          static_cast<std::uint32_t>(random.Next(0.0, 1080.0))};
            test.viewDistance = static_cast<float>(0.05 * std::pow(1.0e6, random.Next()));
        }
        const nvrhi::BufferHandle grids = CreateBuffer(device, sizeof(grid), sizeof(grid), false);
        const nvrhi::BufferHandle input =
            CreateBuffer(device, cases.size() * sizeof(LightGridCase), sizeof(LightGridCase), false);
        const nvrhi::BufferHandle output =
            CreateBuffer(device, cases.size() * sizeof(glm::uvec4), sizeof(glm::uvec4), true);
        REQUIRE(grids);
        REQUIRE(input);
        REQUIRE(output);

        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.visibility = nvrhi::ShaderType::Compute;
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(2));
        const nvrhi::BindingLayoutHandle layout = GpuFactory::CreateLayout(device, layoutDesc);
        REQUIRE(layout);
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(0, grids))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, input))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(2, output));
        const nvrhi::BindingSetHandle set = GpuFactory::CreateSet(device, setDesc, *layout);
        REQUIRE(set);
        rendercore::ComputePipelineRequest request;
        request.shader = {"Test/LightGridTest", "mainCS", nvrhi::ShaderType::Compute, {}};
        request.bindingLayouts.push_back(layout);
        nvrhi::ComputeState state;
        state.pipeline = pipelines.Get(pipelines.RequestNow(request));
        REQUIRE(state.pipeline != nullptr);
        state.bindings.push_back(set);
        const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
        commands->open();
        commands->writeBuffer(grids, &grid, sizeof(grid));
        commands->writeBuffer(input, cases.data(), cases.size() * sizeof(LightGridCase));
        commands->setComputeState(state);
        commands->dispatch(static_cast<std::uint32_t>((cases.size() + 63) / 64));
        commands->close();
        device.GetNvrhi().executeCommandList(commands);
        const std::vector<glm::uvec4> results = ReadBuffer<glm::uvec4>(device, *output, cases.size());

        std::uint32_t wrong = 0;
        std::uint32_t nextTo = 0;
        for (std::size_t i = 0; i < cases.size(); ++i)
        {
            const glm::uvec3 cell(results[i]);
            const glm::uvec3 expected = LightGridLayout::GetCell(grid, cases[i].pixel, cases[i].viewDistance);
            wrong += glm::uvec2(cell) != glm::uvec2(expected) || std::max(cell.z, expected.z) - std::min(cell.z, expected.z) > 1
                    || results[i].w != ((cell.z * grid.gridSize.y + cell.y) * grid.gridSize.x + cell.x) * grid.wordsPerCell
                ? 1u
                : 0u;
            nextTo += cell.z != expected.z ? 1u : 0u;
        }
        CHECK(wrong == 0);
        CHECK(nextTo < 10); // The last bit of the logarithm, exactly at the start of a slice.
    });
}
