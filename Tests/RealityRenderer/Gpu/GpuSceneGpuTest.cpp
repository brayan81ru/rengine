// The scene that stays in the GPU, seen in the image and in the passes that it needs.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <RealityRenderCore/RDG/RdgPass.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;

namespace
{

constexpr std::uint32_t kSize = 64;
constexpr Image::Pixel kEmpty{0, 0, 0, 255};
constexpr std::array<Image::Pixel, 4> kColors{{{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 0, 255}}};

// A quad for each pixel, that covers it exactly, and what the image must be.
struct PixelScene
{
    explicit PixelScene(rhi::Device& device)
        : f(device)
        , quad(f.AddMesh("Quad", MeshSource::Quad()))
        , expected(std::size_t{kSize} * kSize, kEmpty)
    {
        for (std::size_t i = 0; i < kColors.size(); ++i)
        {
            const Image::Pixel& color = kColors[i];
            const auto channel = [&](std::size_t c) { return static_cast<float>(color[c]) / 255.0f; };
            materials[i] = f.AddMaterial(
                "Color" + std::to_string(i),
                MaterialBuilder().Parameter("BaseColorFactor", {channel(0), channel(1), channel(2), 1.0f}));
        }
    }

    static std::size_t GetColor(std::size_t pixel) { return (pixel * 7 + pixel / kSize) % kColors.size(); }

    void Add(std::size_t pixel)
    {
        // At 64 m, with 90 degrees, a pixel is 2 m wide.
        const auto x = static_cast<double>(pixel % kSize);
        const auto y = static_cast<double>(pixel / kSize);
        f.AddInstance(quad, materials[GetColor(pixel)], {2.0 * x - 63.0, 63.0 - 2.0 * y, -64.0});
        pixels.push_back(pixel);
        expected[pixel] = kColors[GetColor(pixel)];
    }

    // Leaves the order of the proxies different, as the ECS does.
    void Remove(std::size_t index)
    {
        expected[pixels[index]] = kEmpty;
        std::swap(f.scene.meshes[index], f.scene.meshes.back());
        std::swap(pixels[index], pixels.back());
        f.scene.meshes.pop_back();
        pixels.pop_back();
    }

    std::uint32_t CountWrong()
    {
        const Image image = f.Render(SceneDebugView::BaseColor);
        std::uint32_t wrong = 0;
        for (std::uint32_t i = 0; i < kSize * kSize; ++i)
        {
            wrong += Image::IsClose(image.At(i % kSize, i / kSize), expected[i]) ? 0u : 1u;
        }
        return wrong;
    }

    RendererFixture f;
    AssetId quad;
    std::array<AssetId, 4> materials;
    std::vector<std::size_t> pixels; // By the index of the proxy.
    std::vector<Image::Pixel> expected;
};

// Of the last frame.
std::size_t CountPasses(const SceneFixture& f, std::string_view name)
{
    return static_cast<std::size_t>(std::ranges::count_if(
        f.graph.GetPasses(), [&](const rendercore::RdgPass& pass) { return std::string_view(pass.name) == name; }));
}

} // namespace

TEST_CASE("GPU scene: objects that come and go, and buffers that grow, leave the exact image")
{
    RunValidated([](rhi::Device& device) {
        PixelScene scene(device);
        for (std::size_t pixel = 0; pixel < kSize * kSize; pixel += 5)
        {
            scene.Add(pixel);
        }
        CHECK(scene.CountWrong() == 0);
        // Free slots in between.
        for (std::size_t i = 0; i < scene.pixels.size(); i += 2)
        {
            scene.Remove(i);
        }
        CHECK(scene.CountWrong() == 0);
        // Those slots again, and three times the initial capacity.
        for (std::size_t pixel = 0; pixel < kSize * kSize; ++pixel)
        {
            if (scene.expected[pixel] == kEmpty)
            {
                scene.Add(pixel);
            }
        }
        REQUIRE(scene.pixels.size() == kSize * kSize);
        CHECK(scene.CountWrong() == 0);
        CHECK(scene.f.sceneRenderer->GetStats().draws == 1);
        // A mesh and materials that others replace, with everything already there.
        scene.f.scene.assets.releasedMeshes.push_back(scene.quad);
        scene.quad = scene.f.AddMesh("Quad", MeshSource::Quad());
        CHECK(scene.CountWrong() == 0);
        // Only one object remains.
        while (scene.pixels.size() > 1)
        {
            scene.Remove(0);
        }
        CHECK(scene.CountWrong() == 0);
        scene.Remove(0);
        CHECK(scene.CountWrong() == 0);
        CHECK(scene.f.sceneRenderer->GetStats().draws == 0);
    });
}

TEST_CASE("GPU scene: 10000 instances are drawn with the calls of 10")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        const std::array<AssetId, 2> meshes{f.AddMesh("Quad", MeshSource::Quad()),
                                            f.AddMesh("Sphere", MeshSource::Sphere(4))};
        const std::array<AssetId, 2> materials{f.AddMaterial("Opaque", MaterialBuilder()),
                                               f.AddMaterial("TwoSided", MaterialBuilder().TwoSided())};
        const auto render = [&](int count) {
            while (static_cast<int>(f.scene.meshes.size()) < count)
            {
                const auto i = f.scene.meshes.size();
                f.AddInstance(meshes[i % 2], materials[i / 2 % 2],
                              {static_cast<double>(i % 100) - 50.0, static_cast<double>(i / 100) - 50.0, -80.0});
            }
            f.Render(SceneDebugView::None);
            CHECK(f.sceneRenderer->GetStats().meshes == static_cast<std::uint32_t>(count));
            CHECK(f.sceneRenderer->GetStats().culledMeshes == 0);
        };
        render(10);
        const std::uint32_t draws = f.sceneRenderer->GetStats().draws;
        CHECK(draws == 4);
        // Not the first frame, which has no second pass of occlusion because there is no previous depth, and declares, once,
        // what makes the environment.
        render(20);
        const std::size_t passes = f.graph.GetPasses().size();
        render(10000);
        CHECK(f.sceneRenderer->GetStats().draws == draws);
        CHECK(f.graph.GetPasses().size() == passes);
    });
}

TEST_CASE("GPU scene: a still scene sends nothing, and a camera that moves only the translations")
{
    RunValidated([](rhi::Device& device) {
        PixelScene scene(device);
        for (std::size_t pixel = 0; pixel < kSize * kSize; pixel += 3)
        {
            scene.Add(pixel);
        }
        constexpr std::string_view kUpload = "UploadPersistentBuffer";
        CHECK(scene.CountWrong() == 0);
        CHECK(CountPasses(scene.f, kUpload) == 5);
        for (int frame = 0; frame < 5; ++frame)
        {
            CHECK(scene.CountWrong() == 0);
            CHECK(CountPasses(scene.f, kUpload) == 0);
        }
        // Everything moves with the camera, to 1000 km: the image is the same one.
        const glm::dvec3 offset(1.0e6, 250.0, -1.0e6);
        scene.f.scene.camera->position += offset;
        for (renderer::MeshProxy& mesh : scene.f.scene.meshes)
        {
            mesh.world.m_position += offset;
        }
        CHECK(scene.CountWrong() == 0);
        CHECK(CountPasses(scene.f, kUpload) == 1); // Only where they were: they are as far from the camera.
        CHECK(scene.CountWrong() == 0);
        CHECK(CountPasses(scene.f, kUpload) == 1); // They have stopped.
        // Only the camera.
        scene.f.scene.camera->position.z += 0.25;
        scene.f.Render(SceneDebugView::BaseColor);
        CHECK(CountPasses(scene.f, kUpload) == 1);
    });
}
