// The culling of instances in compute, compared with the one of the CPU.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"
#include "../../RealityCore/TestAssets.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include "CoreMaterials.h"
#include "Culling/CpuCulling.h"
#include "Culling/CullingReadback.h"
#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Culling/InstanceCulling.h"
#include "Deferred/FrameBuffers.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/SceneBindings.h"
#include "Hzb/HzbView.h"
#include "RendererContext.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Math/Frustum.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/Scene/RelativeScene.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

using namespace reality;
using core::AssetId;
using rendercore::RdgAccess;
using rendercore::RdgBufferId;
using rendercore::RdgLoad;
using renderer::CullingCounters;
using renderer::CullingView;
using renderer::GpuInstanceData;
using renderer::SceneDebugView;
using renderer::VisibleDraw;

namespace
{

using Arguments = nvrhi::DrawIndexedIndirectArguments;

// Both cullings of the same scene, and what the GPU wrote.
struct CullingFixture
{
    explicit CullingFixture(rhi::Device& device)
        : f(device)
        , bindingSets(device)
        , context{device, f.pipelines, *f.tables, f.samplers, bindingSets}
        , resources(renderer::SceneResources::Create(context, materials.registry, *materials.programs, materials.generated))
        , buffers(renderer::FrameBuffers::Create(context))
        , gpuScene(renderer::GpuScene::Create(context))
        , bindings(renderer::SceneBindings::Create(context))
        , cpu(renderer::CpuCulling::Create(context))
        , readback(context)
    {
        REQUIRE(resources);
        REQUIRE(buffers);
        REQUIRE(gpuScene);
        REQUIRE(bindings);
        REQUIRE(cpu);
        gpu = renderer::InstanceCulling::Create(context, *bindings);
        REQUIRE(gpu);
    }

    CullingView GetView(const renderer::CullingSettings& settings)
    {
        REQUIRE(relative.Build(f.scene));
        return CullingView::FromCamera(relative.GetCamera(), SceneFixture::kNear, f.scene.camera->extent, settings,
                                       false);
    }

    // Leaves the results of both in cpu and in commands, visibleDraws and counters. overwritten: written over the slots
    // of the GPU, from the first one, before the culling.
    void Run(const CullingView& view, std::span<const GpuInstanceData> overwritten = {})
    {
        rhi::BufferReadback commandsCopy(f.device);
        rhi::BufferReadback visibleCopy(f.device);
        rhi::BufferReadback countersCopy(f.device);
        std::vector<std::vector<std::byte>> none;
        f.RunFrame(
            [&] {
                REQUIRE(resources->Apply(f.scene.assets));
                if (!f.scene.assets.loadedMeshes.empty() || !f.scene.assets.loadedMaterials.empty())
                {
                    gpuScene->Invalidate();
                }
            },
            [&](rendercore::RenderGraph& graph) {
                bindingSets.BeginFrame();
                REQUIRE(relative.Build(f.scene));
                gpuScene->Update(f.scene, relative, *resources, false);
                buffers->AddUploadPass(graph,
                                       renderer::FrameBuffers::MakeViewConstants(
                                           relative.GetCamera(), SceneFixture::kNear, f.scene.camera->extent));
                const renderer::SceneBufferIds ids = gpuScene->AddUploadPass(graph);
                REQUIRE(ids.IsValid());
                REQUIRE(bindings->Update(*buffers->GetViewBuffer(), *gpuScene, resources->GetMeshes(),
                                         *resources->GetMaterials().GetBuffer()));
                if (!overwritten.empty())
                {
                    REQUIRE(overwritten.size() <= gpuScene->GetInstances().size());
                    graph.AddPass("Overwrite", rendercore::RdgPassKind::Copy)
                        .Write(ids.instances, RdgAccess::CopyWrite, RdgLoad::Keep)
                        .Execute([overwritten, ids](const rendercore::RdgPassContext& pass) {
                            pass.GetCommandList().writeBuffer(&pass.GetBuffer(ids.instances), overwritten.data(),
                                                              overwritten.size_bytes());
                        });
                }

                const RdgBufferId counterBuffer = readback.BeginFrame(graph);
                lists = gpu->AddPasses(graph, *gpuScene, ids, view, renderer::CullingPhase::Single, renderer::HzbView{},
                                       nullptr, counterBuffer);
                readback.AddCopyPass(graph, counterBuffer);
                AddCopy(graph, counterBuffer, countersCopy);
                if (lists.commands != RdgBufferId::Invalid)
                {
                    AddCopy(graph, lists.commands, commandsCopy);
                    AddCopy(graph, lists.visibleDraws, visibleCopy);
                }
            },
            {}, none);
        f.scene.assets.Clear();
        cpu->Run(f.scene, *gpuScene, resources->GetMeshes(), view);

        counters = Read<CullingCounters>(countersCopy)[0];
        commands.clear();
        visibleDraws.clear();
        if (lists.commands != RdgBufferId::Invalid)
        {
            commands = Read<Arguments>(commandsCopy);
            visibleDraws = Read<VisibleDraw>(visibleCopy);
            // The buffers may be larger.
            REQUIRE(commands.size() >= cpu->GetCommands().size());
            commands.resize(cpu->GetCommands().size());
            REQUIRE(visibleDraws.size() >= cpu->GetVisibleDraws().size());
        }
    }

    // The same counters, commands and instances of each command, but for their order.
    void CheckSame() const
    {
        CHECK(counters == cpu->GetCounters());
        CHECK(counters.instances
              == counters.frustumCulledInstances + counters.occludedInstances + counters.visibleInstances);
        const std::span<const Arguments> expected = cpu->GetCommands();
        REQUIRE(commands.size() == expected.size());
        std::uint32_t wrongCommands = 0;
        std::uint32_t wrongInstances = 0;
        for (std::size_t i = 0; i < commands.size(); ++i)
        {
            const Arguments& a = commands[i];
            const Arguments& b = expected[i];
            const bool isSame = a.indexCount == b.indexCount && a.instanceCount == b.instanceCount
                && a.startIndexLocation == b.startIndexLocation && a.baseVertexLocation == b.baseVertexLocation
                && a.startInstanceLocation == b.startInstanceLocation;
            wrongCommands += isSame ? 0u : 1u;
            wrongInstances += isSame && GetSorted(visibleDraws, a) != GetSorted(cpu->GetVisibleDraws(), b) ? 1u : 0u;
        }
        CHECK(wrongCommands == 0);
        CHECK(wrongInstances == 0);
    }

    using DrawKey = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t>;

    static std::vector<DrawKey> GetSorted(std::span<const VisibleDraw> draws, const Arguments& command)
    {
        REQUIRE(std::size_t{command.startInstanceLocation} + command.instanceCount <= draws.size());
        std::vector<DrawKey> keys;
        for (const VisibleDraw& draw : draws.subspan(command.startInstanceLocation, command.instanceCount))
        {
            keys.emplace_back(draw.instance, draw.material, draw.lod);
        }
        std::ranges::sort(keys);
        return keys;
    }

    static void AddCopy(rendercore::RenderGraph& graph, RdgBufferId source, rhi::BufferReadback& copy)
    {
        graph.AddPass("CopyOut", rendercore::RdgPassKind::Copy)
            .Read(source, RdgAccess::CopyRead)
            .Flags(rendercore::RdgPassFlags::NeverCull)
            .Execute([source, &copy](const rendercore::RdgPassContext& pass) {
                CHECK(copy.Record(pass.GetCommandList(), pass.GetBuffer(source)));
            });
    }

    template <class T>
    static std::vector<T> Read(rhi::BufferReadback& copy)
    {
        copy.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        // The query was made after the work, which has already finished.
        for (int i = 0; i < 1000 && !copy.IsReady(); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        std::vector<T> values(static_cast<std::size_t>(copy.GetByteSize() / sizeof(T)));
        REQUIRE(copy.Read(std::as_writable_bytes(std::span(values))));
        return values;
    }

    SceneFixture f;
    CoreMaterials materials;
    rendercore::BindingSetCache bindingSets;
    renderer::RendererContext context;
    std::unique_ptr<renderer::SceneResources> resources;
    std::unique_ptr<renderer::FrameBuffers> buffers;
    std::unique_ptr<renderer::GpuScene> gpuScene;
    std::unique_ptr<renderer::SceneBindings> bindings;
    std::unique_ptr<renderer::CpuCulling> cpu;
    std::unique_ptr<renderer::InstanceCulling> gpu;
    renderer::CullingReadback readback;
    renderer::RelativeScene relative;

    renderer::InstanceDrawLists lists;
    std::vector<Arguments> commands;
    std::vector<VisibleDraw> visibleDraws;
    CullingCounters counters;
};

struct Camera
{
    glm::dvec3 position{0.0};
    glm::dquat rotation{1.0, 0.0, 0.0, 0.0};
};

const std::array<Camera, 6> kCameras{
    {{},
     {{3.0, -2.0, 11.0}, glm::angleAxis(0.7, glm::dvec3(0.0, 1.0, 0.0))},
     {{-25.0, 14.0, -30.0}, glm::angleAxis(-1.9, glm::normalize(glm::dvec3(0.3, 1.0, -0.2)))},
     {{0.0, 60.0, 0.0}, glm::angleAxis(-1.5, glm::dvec3(1.0, 0.0, 0.0))},
     {{0.0, 0.0, 400.0}, {1.0, 0.0, 0.0, 0.0}}, // Everything far away.
     {{0.0, 0.0, 400.0}, glm::angleAxis(3.1, glm::dvec3(0.0, 1.0, 0.0))}}}; // Everything behind.

void SetCamera(SceneFixture& f, const Camera& camera)
{
    f.scene.camera->position = camera.position;
    f.scene.camera->rotation = camera.rotation;
}

// Whether the last bit could decide if the object is in the view, or its level of detail: there the GPU and the CPU may
// differ. In double, apart from both.
bool IsOnThreshold(const renderer::MeshProxy& proxy, const glm::dvec3& cameraPosition, const CullingView& view,
                   std::span<const float> errors)
{
    constexpr double kMargin = 1.0e-3;
    const glm::dmat3 matrix = glm::mat3_cast(proxy.world.m_rotation)
        * glm::dmat3(glm::dvec3(proxy.world.m_scale.x, 0.0, 0.0), glm::dvec3(0.0, proxy.world.m_scale.y, 0.0),
                     glm::dvec3(0.0, 0.0, proxy.world.m_scale.z));
    const glm::dmat3 absolute(glm::abs(matrix[0]), glm::abs(matrix[1]), glm::abs(matrix[2]));
    const glm::dvec3 localExtents(proxy.localBounds.GetExtents());
    const glm::dvec3 center =
        matrix * glm::dvec3(proxy.localBounds.GetCenter()) + (proxy.world.m_position - cameraPosition);
    const glm::dvec3 extents = absolute * localExtents;
    // Kept: the range would refer to a temporary that is already gone.
    const core::Frustum frustum(view.viewProjection);
    for (const glm::vec4& plane : frustum.GetPlanes())
    {
        const glm::dvec3 normal(plane);
        const double distance =
            glm::dot(normal, center) + glm::dot(glm::abs(normal), extents) + static_cast<double>(plane.w);
        // The far plane is infinite: its normal is zero.
        if (glm::length(normal) > 0.0 && std::abs(distance) < kMargin * glm::length(normal))
        {
            return true;
        }
    }
    const double scale = std::max({glm::length(matrix[0]), glm::length(matrix[1]), glm::length(matrix[2])});
    const double distance = std::max(glm::length(center) - glm::length(localExtents) * scale, double{view.minDistance});
    return std::ranges::any_of(errors, [&](float error) {
        const double projected = double{error} * scale * double{view.errorScale};
        return error > 0.0f && std::abs(projected - distance) < kMargin * distance;
    });
}

constexpr std::array<float, 4> kSphereErrors{0.0f, 0.02f, 0.07f, 0.3f};
constexpr std::array<float, 2> kBoxErrors{0.0f, 0.5f}; // Of TestMesh.

std::vector<std::byte> MakeSphere()
{
    const std::array<MeshSource, 4> lods{MeshSource::Sphere(24), MeshSource::Sphere(12), MeshSource::Sphere(6),
                                         MeshSource::Sphere(3)};
    return MeshSource::Build(lods, kSphereErrors);
}

struct Assets
{
    explicit Assets(SceneFixture& f)
        : sphere(f.AddMesh("Sphere", MakeSphere()))
        , box(f.AddMesh("Box", TestMesh().Build()))
        , quad(f.AddMesh("Quad", MeshSource::Quad()))
        , materials{f.AddMaterial("Opaque", MaterialBuilder()),
                    f.AddMaterial("Masked", MaterialBuilder().Blend(core::MaterialBlendMode::Masked)),
                    f.AddMaterial("TwoSided", MaterialBuilder().TwoSided()),
                    f.AddMaterial("Blend", MaterialBuilder().Blend(core::MaterialBlendMode::Blend))}
    {
    }

    AssetId sphere;
    AssetId box; // Two submeshes in its first LOD and one in the other.
    AssetId quad;
    std::array<AssetId, 4> materials;
};

// Around the origin, with everything that decides something at random. None is on a threshold of the cameras.
void AddRandomInstances(CullingFixture& fixture, const Assets& assets, int count,
                        std::span<const renderer::CullingSettings> settings)
{
    SceneFixture& f = fixture.f;
    std::mt19937 random(11);
    const auto unit = [&random] { return static_cast<double>(random()) / 4294967295.0 * 2.0 - 1.0; };
    std::vector<std::pair<glm::dvec3, CullingView>> views;
    for (const Camera& camera : kCameras)
    {
        SetCamera(f, camera);
        for (const renderer::CullingSettings& setting : settings)
        {
            views.emplace_back(camera.position, fixture.GetView(setting));
        }
    }
    for (int added = 0; added < count;)
    {
        const std::uint32_t kind = random() % 20;
        const bool isBox = kind < 8;
        const AssetId mesh = isBox ? assets.box : kind < 16 ? assets.sphere : kind < 19 ? assets.quad : AssetId{99};
        renderer::MeshProxy& proxy =
            f.AddInstance(mesh, assets.materials[random() % 4], {unit() * 40.0, unit() * 40.0, unit() * 40.0});
        f.scene.materials.push_back(assets.materials[random() % 4]);
        proxy.materialCount = 2;
        proxy.isSelected = random() % 4 == 0;
        proxy.world.m_rotation = glm::angleAxis(unit() * 3.0, glm::normalize(glm::dvec3(unit(), unit(), 0.1)));
        proxy.world.m_scale = {unit() * 2.0, unit() * 2.0, unit() * 2.0};
        proxy.localBounds = core::Aabb(glm::vec3(-1.0f, -0.5f, -1.0f), glm::vec3(1.0f, 1.0f, 0.75f));
        const std::span<const float> errors = isBox ? std::span<const float>(kBoxErrors) : kSphereErrors;
        if (std::ranges::any_of(views, [&](const auto& view) {
                return IsOnThreshold(proxy, view.first, view.second, errors);
            }))
        {
            f.scene.meshes.pop_back();
            continue;
        }
        ++added;
    }
}

} // namespace

TEST_CASE("Instance culling: the counters and the instances of each command are those of the CPU")
{
    RunValidated([](rhi::Device& device) {
        CullingFixture fixture(device);
        SceneFixture& f = fixture.f;
        const Assets assets(f);
        std::array<renderer::CullingSettings, 3> settings;
        settings[1].maxErrorPixels = 0.25f;
        settings[2].isFrustumCulling = false;
        settings[2].maxErrorPixels = 6.0f;
        AddRandomInstances(fixture, assets, 5000, settings);

        std::uint32_t mostCulled = 0;
        std::uint32_t leastCulled = 0xFFFFFFFF;
        std::vector<std::uint32_t> lodUses;
        for (std::size_t camera = 0; camera < kCameras.size(); ++camera)
        {
            CAPTURE(camera);
            SetCamera(f, kCameras[camera]);
            for (std::size_t i = 0; i < settings.size(); ++i)
            {
                CAPTURE(i);
                const CullingView view = fixture.GetView(settings[i]);
                fixture.Run(view);
                fixture.CheckSame();
                CHECK(fixture.counters.droppedItems == 0);
                CHECK(fixture.counters.instances > 4000);
                if (settings[i].isFrustumCulling)
                {
                    mostCulled = std::max(mostCulled, fixture.counters.frustumCulledInstances);
                    leastCulled = std::min(leastCulled, fixture.counters.frustumCulledInstances);
                }
                for (const Arguments& command : fixture.commands)
                {
                    for (const auto& [slot, material, lod] : CullingFixture::GetSorted(fixture.visibleDraws, command))
                    {
                        lodUses.resize(std::max<std::size_t>(lodUses.size(), lod + 1));
                        ++lodUses[lod];
                    }
                }
                fixture.Run(view.ForSelection());
                fixture.CheckSame();
                CHECK(fixture.counters.instances > 1000);
                CHECK(fixture.counters.instances < 1500);
            }
        }
        // The cameras see all of it, none and something in between, and every LOD of every mesh is used.
        CHECK(leastCulled == 0);
        CHECK(mostCulled > 4000);
        CHECK(lodUses.size() == 7);
        CHECK(std::ranges::count(lodUses, 0u) == 0);
    });
}

TEST_CASE("Instance culling: objects that come, go and change, as in the CPU")
{
    RunValidated([](rhi::Device& device) {
        CullingFixture fixture(device);
        SceneFixture& f = fixture.f;
        const Assets assets(f);
        const std::array<renderer::CullingSettings, 1> settings{};
        AddRandomInstances(fixture, assets, 1500, settings);
        std::mt19937 random(3);
        for (int frame = 0; frame < 8; ++frame)
        {
            CAPTURE(frame);
            SetCamera(f, kCameras[static_cast<std::size_t>(frame) % 4]);
            // Free slots in between, and another order.
            for (int i = 0; i < 150; ++i)
            {
                std::swap(f.scene.meshes[random() % f.scene.meshes.size()], f.scene.meshes.back());
                f.scene.meshes.pop_back();
            }
            for (int i = 0; i < 100; ++i)
            {
                renderer::MeshProxy& proxy = f.scene.meshes[random() % f.scene.meshes.size()];
                proxy.isSelected = !proxy.isSelected;
                f.scene.materials[proxy.firstMaterial] = assets.materials[random() % 4];
            }
            fixture.Run(fixture.GetView(settings[0]));
            fixture.CheckSame();
            // The readback has the previous frame, which the GPU has already finished.
            if (frame > 0)
            {
                CHECK(fixture.readback.Get().instances > fixture.counters.instances);
            }
        }
    });
}

TEST_CASE("Instance culling: the level of detail can be forced")
{
    RunValidated([](rhi::Device& device) {
        CullingFixture fixture(device);
        const Assets assets(fixture.f);
        renderer::CullingSettings settings;
        settings.isFrustumCulling = false;
        AddRandomInstances(fixture, assets, 500, std::span(&settings, 1));
        SetCamera(fixture.f, {});
        std::vector<std::uint32_t> triangles;
        for (const std::int32_t lod : {0, 1, 2, 3, 100, 0x7FFFFFFF})
        {
            CAPTURE(lod);
            settings.forcedLod = lod;
            fixture.Run(fixture.GetView(settings));
            fixture.CheckSame();
            triangles.push_back(fixture.counters.triangles);
        }
        CHECK(triangles[0] > triangles[1]);
        CHECK(triangles[1] > triangles[2]);
        CHECK(triangles[2] > triangles[3]);
        CHECK(triangles[3] == triangles[4]);
        CHECK(triangles[3] == triangles[5]);
    });
}

TEST_CASE("Instance culling: scenes without anything to draw")
{
    RunValidated([](rhi::Device& device) {
        CullingFixture fixture(device);
        SceneFixture& f = fixture.f;
        const renderer::CullingSettings settings{};
        const auto check = [&](const CullingCounters& expected, bool hasLists) {
            fixture.Run(fixture.GetView(settings));
            CHECK((fixture.lists.commands != RdgBufferId::Invalid) == hasLists);
            CHECK((fixture.lists.visibleDraws != RdgBufferId::Invalid) == hasLists);
            CHECK(fixture.counters == expected);
            CHECK(fixture.cpu->GetCounters() == expected);
        };
        check({}, false);

        const Assets assets(f);
        f.AddInstance(AssetId{99}, assets.materials[0], {0.0, 0.0, -5.0}); // Not loaded.
        check({}, false);

        // Only what blends: it is visible, but these passes do not draw it.
        f.AddInstance(assets.quad, assets.materials[3], {0.0, 0.0, -5.0});
        check({.instances = 1, .visibleInstances = 1}, false);

        // Everything out of the view: there are commands, without instances.
        f.scene.meshes.clear();
        f.AddInstance(assets.quad, assets.materials[0], {0.0, 0.0, 5.0});
        check({.instances = 1, .frustumCulledInstances = 1}, true);
        fixture.CheckSame();
        REQUIRE(fixture.commands.size() == 1);
        CHECK(fixture.commands[0].instanceCount == 0);

        f.scene.meshes.clear();
        check({}, false);
    });
}

TEST_CASE("Instance culling: what does not fit in the range of a command is counted, and reported once")
{
    RunValidated([](rhi::Device& device) {
        CullingFixture fixture(device);
        SceneFixture& f = fixture.f;
        const Assets assets(f);
        // The ranges have room for all the instances that the CPU knows, so nothing can be dropped. Here the GPU is
        // given other ones: those of the quads become boxes. All the indices are still valid.
        constexpr std::uint32_t kBoxes = 3;
        constexpr std::uint32_t kQuads = 700;
        for (std::uint32_t i = 0; i < kBoxes + kQuads; ++i)
        {
            f.AddInstance(i < kBoxes ? assets.box : assets.quad, assets.materials[0], {0.0, 0.0, -5.0 - 0.01 * i});
            f.scene.materials.push_back(assets.materials[0]);
            f.scene.meshes.back().materialCount = 2;
        }
        renderer::CullingSettings settings;
        settings.forcedLod = 0;
        const CullingView view = fixture.GetView(settings);
        fixture.Run(view);
        fixture.CheckSame();
        CHECK(fixture.counters.droppedItems == 0);

        const std::span<const GpuInstanceData> known = fixture.gpuScene->GetInstances();
        const std::vector<GpuInstanceData> right(known.begin(), known.end());
        std::vector<GpuInstanceData> wrong = right;
        REQUIRE(fixture.gpuScene->GetProxySlots()[kBoxes] == kBoxes);
        std::fill(wrong.begin() + kBoxes, wrong.end(), right[0]);

        const auto log = std::make_shared<MemoryLogSink>();
        const auto countWarnings = [&log] {
            return std::ranges::count_if(log->m_entries, [](const MemoryLogSink::Entry& entry) {
                return entry.m_level == core::LogLevel::Warning
                    && entry.m_message.find("did not fit") != std::string::npos;
            });
        };
        const ScopedLogSink scope(log);
        for (int frame = 0; frame < 3; ++frame)
        {
            CAPTURE(frame);
            fixture.Run(view, wrong);
            CHECK(fixture.counters.instances == kBoxes + kQuads);
            CHECK(fixture.counters.visibleInstances == kBoxes + kQuads);
            CHECK(fixture.counters.droppedItems == kQuads * 2); // One for each submesh.
            CHECK(fixture.counters.triangles == kBoxes * 2);
            REQUIRE(fixture.commands.size() == 4); // Three of both LODs of the boxes, and the quads.
            std::uint32_t full = 0;
            for (std::size_t i = 0; i < fixture.commands.size(); ++i)
            {
                const Arguments& command = fixture.commands[i];
                CHECK(command.startInstanceLocation == fixture.cpu->GetCommands()[i].startInstanceLocation);
                CHECK((command.instanceCount == 0 || command.instanceCount == kBoxes));
                full += command.instanceCount == kBoxes ? 1u : 0u;
                const auto draws = CullingFixture::GetSorted(fixture.visibleDraws, command);
                CHECK(std::ranges::adjacent_find(draws) == draws.end()); // Every place has another instance.
                CHECK(std::ranges::all_of(draws, [](const auto& draw) { return std::get<0>(draw) < kBoxes + kQuads; }));
            }
            CHECK(full == 2);
        }
        CHECK(countWarnings() == 1);
        fixture.Run(view, right);
        CHECK(fixture.readback.Get().droppedItems == kQuads * 2);
        fixture.Run(view);
        fixture.CheckSame();
        CHECK(fixture.readback.Get().droppedItems == 0);
        CHECK(countWarnings() == 1);
        // It happens again: another warning.
        fixture.Run(view, wrong);
        fixture.Run(view, right);
        CHECK(countWarnings() == 2);
    });
}

TEST_CASE("Instance culling: the image is the same with r.Culling.OnCpu")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::SRGBA8_UNORM, 256, 256);
        const AssetId sphere = f.AddMesh("Sphere", MakeSphere());
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        std::vector<AssetId> materials;
        for (int i = 0; i < 6; ++i)
        {
            MaterialBuilder builder;
            const float red = 0.15f * static_cast<float>(i + 1);
            builder.Parameter("BaseColorFactor", {red, i % 2 == 0 ? 0.9f : 0.2f, 0.5f, 1.0f});
            if (i % 3 == 1)
            {
                builder.TwoSided();
            }
            if (i % 3 == 2)
            {
                builder.Blend(core::MaterialBlendMode::Masked);
            }
            materials.push_back(f.AddMaterial("Material" + std::to_string(i), builder));
        }
        std::mt19937 random(21);
        const auto unit = [&random] { return static_cast<double>(random()) / 4294967295.0 * 2.0 - 1.0; };
        for (int i = 0; i < 800; ++i)
        {
            renderer::MeshProxy& proxy = f.AddInstance(i % 4 == 0 ? quad : sphere, materials[random() % 6],
                                                       {unit() * 30.0, unit() * 30.0, unit() * 30.0});
            proxy.world.m_rotation = glm::angleAxis(unit() * 3.0, glm::normalize(glm::dvec3(unit(), unit(), 0.1)));
            proxy.world.m_scale = {1.0 + unit() * 0.5, i % 5 == 0 ? -1.0 : 1.0, 1.0};
            proxy.isSelected = i % 50 == 0;
        }
        f.scene.environment.emplace().intensity = 1.0f;
        f.scene.directionalLights.emplace_back();

        // The CPU does not know what is hidden.
        const ScopedCVar occlusion("r.Culling.Occlusion", false);
        ScopedCVar onCpu("r.Culling.OnCpu", false);
        std::uint32_t mostCulled = 0;
        for (const float error : {1.0f, 8.0f})
        {
            const ScopedCVar maxError("r.Mesh.MaxErrorPixels", error);
            for (std::size_t camera = 0; camera < 4; ++camera)
            {
                CAPTURE(error);
                CAPTURE(camera);
                SetCamera(f, kCameras[camera]);
                for (const SceneDebugView view : {SceneDebugView::None, SceneDebugView::Normal, SceneDebugView::Depth})
                {
                    onCpu.Set(false);
                    f.RenderBytes(view);
                    const std::vector<std::byte> gpuImage = f.RenderBytes(view);
                    const renderer::SceneRendererStats gpuStats = f.sceneRenderer->GetStats();
                    onCpu.Set(true);
                    const std::vector<std::byte> cpuImage = f.RenderBytes(view);
                    CHECK((gpuImage == cpuImage));
                    CHECK(gpuStats == f.sceneRenderer->GetStats());
                    CHECK(gpuStats.culling.visibleInstances > 20);
                    mostCulled = std::max(mostCulled, gpuStats.culledMeshes);
                    CHECK(gpuStats.triangles > 0);
                }
            }
        }
        CHECK(mostCulled > 400);
    });
}

TEST_CASE("Instance culling: the time of the GPU with 100000 instances")
{
    RunValidated([](rhi::Device& device) {
        CullingFixture fixture(device);
        SceneFixture& f = fixture.f;
        const Assets assets(f);
        const ScopedCVar timings("r.RDG.GpuTimings", true);
        rendercore::RdgGpuTimer timer(device);
        rendercore::RdgExecutor executor(device, f.pool, &timer);
        std::mt19937 random(2);
        for (int i = 0; i < 100000; ++i)
        {
            const auto at = [&random] { return static_cast<double>(random() % 20000) * 0.01 - 100.0; };
            f.AddInstance(i % 2 == 0 ? assets.sphere : assets.quad, assets.materials[random() % 3], {at(), at(), at()});
        }
        f.usedExecutor = &executor;
        const CullingView view = fixture.GetView({});
        fixture.Run(view);
        fixture.CheckSame();
        fixture.Run(view);
        fixture.Run(view);
        float milliseconds = 0.0f;
        for (const rendercore::RdgGroupTiming& group : timer.GetTimings())
        {
            milliseconds += std::string_view(group.name) == "InstanceCulling" ? group.milliseconds : 0.0f;
        }
        // The times of a portability implementation are approximate, and may be 0: see RdgGpuTimer.
        const bool isTimed = milliseconds > 0.0f || device.GetCaps().isPortabilitySubset;
        CHECK(isTimed);
        MESSAGE("100000 instances, " << fixture.counters.visibleInstances << " visible: " << milliseconds << " ms");
    });
}
