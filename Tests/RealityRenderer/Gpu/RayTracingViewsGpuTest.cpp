// The rays from the camera against what raster draws: they find the same triangles, with the same material and the same
// holes. With the views of r.Debug.View that compare them, and synchronization validation.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"
#include "TestMaterialShaders.h"

#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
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
using core::MaterialAddressMode;
using core::MaterialBlendMode;
using core::MaterialFilter;
using renderer::SceneDebugView;
using Texel = std::array<std::uint8_t, 4>;

namespace
{

constexpr const char* kEnabled = "r.RayTracing.Enabled";
constexpr const char* kDisabledFeatures = "r.Device.DisabledFeatures";
constexpr const char* kLod = "r.Mesh.Lod";
constexpr const char* kMaxError = "r.Mesh.MaxErrorPixels";
constexpr Image::Pixel kBlack{0, 0, 0, 255};

template <class Test>
void RunWithRays(Test&& test)
{
    const ScopedCVar enabled(kEnabled, true);
    RunValidated([&](rhi::Device& device) {
        if (!rhi::RayTracingSupport::IsEnabled(device.GetCaps()))
        {
            MESSAGE("SKIPPED: no ray tracing on this device");
            return;
        }
        test(device);
    });
}

// The three views of a frame that does not change.
struct RayImages
{
    explicit RayImages(RendererFixture& f)
        : raster(f.Render(SceneDebugView::BaseColor))
        , rays(f.Render(SceneDebugView::RayTracedBaseColor))
        , difference(f.Render(SceneDebugView::RayTracedDifference))
    {
    }

    // Whether some pixel of image around this one, or itself, has that color. A sample on an edge may fall on either side.
    static bool HasNear(const Image& image, std::uint32_t x, std::uint32_t y, const Image::Pixel& color)
    {
        for (std::uint32_t row = y == 0 ? 0 : y - 1; row <= std::min(y + 1, image.height - 1); ++row)
        {
            for (std::uint32_t column = x == 0 ? 0 : x - 1; column <= std::min(x + 1, image.width - 1); ++column)
            {
                if (Image::IsClose(image.At(column, row), color))
                {
                    return true;
                }
            }
        }
        return false;
    }

    template <class Function>
    std::uint32_t Count(Function&& isCounted) const
    {
        std::uint32_t count = 0;
        for (std::uint32_t y = 0; y < raster.height; ++y)
        {
            for (std::uint32_t x = 0; x < raster.width; ++x)
            {
                count += isCounted(x, y) ? 1u : 0u;
            }
        }
        return count;
    }

    std::uint32_t CountDrawn() const { return raster.CountDifferent(kBlack); }

    // Pixels whose color the other image does not have there nor next to it.
    std::uint32_t CountWrongColors() const
    {
        return Count([&](std::uint32_t x, std::uint32_t y) {
            return !HasNear(raster, x, y, rays.At(x, y)) || !HasNear(rays, x, y, raster.At(x, y));
        });
    }

    std::uint32_t CountDifferentColors() const
    {
        return Count([&](std::uint32_t x, std::uint32_t y) { return !Image::IsClose(raster.At(x, y), rays.At(x, y)); });
    }

    // Red or blue.
    bool IsDifferent(std::uint32_t x, std::uint32_t y) const
    {
        const Image::Pixel pixel = difference.At(x, y);
        return std::abs(pixel[0] - pixel[2]) > 2;
    }

    std::uint32_t CountDifferentDistances() const
    {
        return Count([&](std::uint32_t x, std::uint32_t y) { return IsDifferent(x, y); });
    }

    Image raster;
    Image rays;
    Image difference;
};

// maxOnEdges: pixels where a sample may fall on another side of an edge. The ones of the tests are about twice those that
// a Radeon RX 7900 XTX gives.
RayImages CheckSame(RendererFixture& f, std::uint32_t minDrawn, std::uint32_t maxOnEdges)
{
    const RayImages images(f);
    CHECK(images.CountDrawn() >= minDrawn);
    CHECK(images.CountWrongColors() == 0);
    CHECK(images.CountDifferentColors() <= maxOnEdges);
    CHECK(images.CountDifferentDistances() <= maxOnEdges);
    return images;
}

struct RayFixture : RendererFixture
{
    explicit RayFixture(rhi::Device& usedDevice, nvrhi::Format format = nvrhi::Format::SRGBA8_UNORM,
                        RegisterShaders registerShaders = nullptr)
        : RendererFixture(usedDevice, format, 256, 256, registerShaders)
    {
    }

    AssetId AddColor(const std::string& name, const glm::vec3& color)
    {
        return AddMaterial(name, MaterialBuilder().Parameter("BaseColorFactor", {color.r, color.g, color.b, 1.0f}));
    }

    // Behind everything, on the whole screen.
    void AddWall(double z = -8.0)
    {
        AddInstance(AddMesh("Wall", MeshSource::Quad()), AddColor("Wall", {0.1f, 0.7f, 0.2f}), {0.0, 0.0, z})
            .world.m_scale = glm::dvec3(12.0);
    }

    // Columns of texels with the same color and these opacities.
    AssetId AddAlphas(const std::string& name, std::span<const std::uint8_t> alphas)
    {
        std::vector<Texel> texels;
        for (const std::uint8_t alpha : alphas)
        {
            texels.push_back({255, 255, 255, alpha});
        }
        return AddTexture(name, static_cast<std::uint32_t>(texels.size()), 1, texels);
    }

    // The same triangles in both images.
    ScopedCVar lod{kLod, std::int32_t{0}};
    ScopedCVar maxError{kMaxError, 0.1f};
};

glm::dquat Turn(double yaw, double pitch = 0.0)
{
    return glm::angleAxis(yaw, glm::dvec3(0.0, 1.0, 0.0)) * glm::angleAxis(pitch, glm::dvec3(1.0, 0.0, 0.0));
}

MeshSource MovedQuad(float x, float scaleX)
{
    MeshSource quad = MeshSource::Quad();
    for (MeshSource::Vertex& vertex : quad.vertices)
    {
        vertex.position.x = vertex.position.x * scaleX + x;
    }
    return quad;
}

std::vector<std::byte> ReadSphere()
{
    std::ifstream file(std::filesystem::path(REALITY_CLUSTER_MESH_DIR) / "Sphere.rmesh", std::ios::binary);
    const std::vector<char> characters((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto bytes = std::as_bytes(std::span(characters));
    return {bytes.begin(), bytes.end()};
}

} // namespace

TEST_CASE("Ray tracing views: indices of 16 and 32 bits, submeshes, colors, textures of both sets and mirrored instances")
{
    RunWithRays([](rhi::Device& device) {
        for (const nvrhi::Format format : {nvrhi::Format::SRGBA8_UNORM, nvrhi::Format::RGBA8_UNORM})
        {
            CAPTURE(nvrhi::getFormatInfo(format).name);
            RayFixture f(device, format);
            const std::array<Texel, 4> texels{
                {{255, 40, 40, 255}, {40, 255, 40, 255}, {40, 40, 255, 255}, {250, 250, 40, 255}}};
            const AssetId colors = f.AddTexture("Colors", 2, 2, texels);
            const auto addTextured = [&](const char* name, std::uint8_t set, MaterialAddressMode mode) {
                return f.AddMaterial(name, MaterialBuilder()
                                               .Parameter("BaseColorFactor", {0.9f, 0.8f, 0.7f, 1.0f})
                                               .Texture("BaseColorTexture", colors, MaterialFilter::Nearest, set)
                                               .Address(mode, mode));
            };
            const AssetId first = addTextured("First", 0, MaterialAddressMode::Repeat);
            const AssetId second = addTextured("Second", 1, MaterialAddressMode::MirroredRepeat);
            const AssetId plain = f.AddColor("Plain", {0.2f, 0.3f, 0.9f});

            MeshSource painted = MeshSource::Waves(20); // 441 vertices.
            painted.texCoords1.resize(painted.vertices.size());
            painted.colors.resize(painted.vertices.size());
            for (std::size_t i = 0; i < painted.vertices.size(); ++i)
            {
                painted.texCoords1[i] = painted.vertices[i].texCoord * 3.0f - 1.0f;
                // The same in the whole mesh: what is interpolated has its own rounding on each side.
                painted.colors[i] = {255, 128, 200, 255};
            }
            const std::array<MeshSource, 3> parts{MovedQuad(-0.7f, 0.25f), MovedQuad(0.0f, 0.3f), MovedQuad(0.7f, 0.2f)};
            const AssetId paintedMesh = f.AddMesh("Painted", painted);
            const AssetId large = f.AddMesh("Large", MeshSource::Waves(260)); // 68121 vertices.
            const AssetId box = f.AddMesh("Box", MeshSource::Box());
            const AssetId three = f.AddMesh("Three", MeshSource::BuildSubmeshes(parts));
            f.AddWall();
            f.AddInstance(paintedMesh, second, {-2.4, 2.4, -4.0}).world.m_rotation = Turn(0.4, 0.3);
            f.AddInstance(paintedMesh, first, {0.0, 2.4, -4.0}).world.m_scale = {-1.0, 1.0, 2.0};
            f.AddInstance(large, plain, {2.4, 2.4, -4.0}).world.m_rotation = Turn(-0.5);
            f.AddInstance(box, first, {-2.4, 0.0, -5.0}).world.m_rotation = Turn(0.7, 0.5);
            renderer::MeshProxy& mirrored = f.AddInstance(box, second, {2.6, 0.0, -5.0});
            mirrored.world.m_scale = {1.0, -0.5, 1.2};
            mirrored.world.m_rotation = Turn(-0.7, 0.5);
            const renderer::MeshProxy submeshes = f.AddInstance(three, first, {0.0, -2.2, -4.0});
            f.scene.materials.push_back(plain);
            f.scene.materials.push_back(AssetId{}); // The default one.
            f.scene.meshes.back().materialCount = 3;
            CHECK(submeshes.materialCount == 1);
            CheckSame(f, 60000, 10);

            // Far from the origin and with a camera that turns.
            f.scene.camera->rotation = Turn(0.05, -0.03);
            for (renderer::MeshProxy& mesh : f.scene.meshes)
            {
                mesh.world.m_position += glm::dvec3(1.0e6, 0.0, -1.0e6);
            }
            f.scene.camera->position += glm::dvec3(1.0e6, 0.0, -1.0e6);
            CheckSame(f, 55000, 10);
        }
    });
}

TEST_CASE("Ray tracing views: masked materials have the same holes, also with another cutoff and when they change")
{
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device);
        f.AddWall();
        const std::array<std::uint8_t, 8> alphas{0, 80, 120, 150, 180, 220, 255, 30};
        const AssetId texture = f.AddAlphas("Alphas", alphas);
        const auto make = [&](float cutoff) {
            return MaterialBuilder().Blend(MaterialBlendMode::Masked).AlphaCutoff(cutoff);
        };
        const AssetId master = f.AddMaterial("Master", make(0.5f)
                                                           .Parameter("BaseColorFactor", {0.9f, 0.1f, 0.1f, 1.0f})
                                                           .Texture("BaseColorTexture", texture));
        const AssetId instance = f.AddMaterial("Instance", make(0.8f).Parent(master));
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.AddInstance(quad, master, {-1.5, 0.0, -3.0});
        f.AddInstance(quad, instance, {1.5, 0.0, -3.0}).world.m_rotation = Turn(0.5);

        const auto countRed = [](const Image& image, bool isRight) {
            std::uint32_t count = 0;
            for (std::uint32_t y = 0; y < image.height; ++y)
            {
                for (std::uint32_t x = 0; x < image.width / 2; ++x)
                {
                    const Image::Pixel pixel = image.At(isRight ? x + image.width / 2 : x, y);
                    count += pixel[0] > pixel[1] ? 1u : 0u;
                }
            }
            return count;
        };
        // How many of the 8 columns are left in each one, with a quad of 85 x 85 pixels and another one turned.
        const auto check = [&](std::uint32_t left, std::uint32_t right) {
            const RayImages images = CheckSame(f, 65536, 4);
            const std::uint32_t leftCount = countRed(images.rays, false);
            const std::uint32_t rightCount = countRed(images.rays, true);
            CAPTURE(leftCount);
            CAPTURE(rightCount);
            CHECK(std::abs(static_cast<int>(leftCount) - static_cast<int>(left * 85 * 85 / 8)) < 300);
            CHECK(std::abs(static_cast<int>(rightCount) - static_cast<int>(right * 440)) < 120);
        };
        check(4, 2); // From 150 and from 220, of 255.
        f.scene.assets.materialParameters.push_back(
            {master, "BaseColorFactor", core::MaterialParameterType::Float4, {0.9f, 0.1f, 0.1f, 0.82f}});
        check(3, 1); // From 180 * 0.82, which is above 0.5, and only 255 * 0.82, above 0.8.
    });
}

TEST_CASE("Ray tracing views: one and two sides, also mirrored")
{
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device);
        f.AddWall();
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        const AssetId oneSided = f.AddColor("OneSided", {0.9f, 0.1f, 0.1f});
        const AssetId twoSided = f.AddMaterial(
            "TwoSided", MaterialBuilder().TwoSided().Parameter("BaseColorFactor", {0.1f, 0.1f, 0.9f, 1.0f}));
        for (int i = 0; i < 8; ++i)
        {
            renderer::MeshProxy& proxy = f.AddInstance(quad, i < 4 ? oneSided : twoSided,
                                                       {-3.6 + 2.4 * (i % 4), i < 4 ? 1.5 : -1.5, -5.0});
            proxy.world.m_scale = {i % 2 == 0 ? 1.0 : -1.0, 1.0, 1.0};
            proxy.world.m_rotation = Turn(i % 4 < 2 ? 0.2 : 0.2 + 3.14159265);
        }
        const RayImages images = CheckSame(f, 65536, 4);
        const auto count = [&](int channel) {
            return images.Count([&](std::uint32_t x, std::uint32_t y) {
                const Image::Pixel pixel = images.rays.At(x, y);
                return pixel[channel] > pixel[1] && pixel[channel] > pixel[2 - channel];
            });
        };
        const std::uint32_t red = count(0);
        const std::uint32_t blue = count(2);
        CAPTURE(red);
        CAPTURE(blue);
        CHECK(red > 4000);
        CHECK(blue > red + red / 2); // Twice as many: also those that are seen from behind.
    });
}

TEST_CASE("Ray tracing views: the rays go through the submeshes that blend")
{
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device);
        f.AddWall();
        const std::array<MeshSource, 2> parts{MovedQuad(-0.5f, 0.4f), MovedQuad(0.5f, 0.4f)};
        const AssetId mesh = f.AddMesh("Two", MeshSource::BuildSubmeshes(parts));
        const AssetId opaque = f.AddColor("Opaque", {0.9f, 0.1f, 0.1f});
        const AssetId glass = f.AddMaterial("Glass", MaterialBuilder()
                                                         .Blend(MaterialBlendMode::Blend)
                                                         .Parameter("BaseColorFactor", {0.1f, 0.1f, 0.9f, 0.9f}));
        for (const bool isFirst : {true, false})
        {
            f.AddInstance(mesh, isFirst ? opaque : glass, {0.0, isFirst ? 1.2 : -1.2, -3.0}).materialCount = 2;
            f.scene.materials.push_back(isFirst ? glass : opaque);
        }
        const RayImages images = CheckSame(f, 65536, 4);
        // The centers of the four submeshes, at 0.5 / 3 and 1.2 / 3 of the half of the image.
        const Image::Pixel wall = images.rays.At(4, 128);
        CHECK(images.rays.At(107, 77)[0] > 200);
        CHECK(images.rays.At(149, 77) == wall);
        CHECK(images.rays.At(107, 179) == wall);
        CHECK(images.rays.At(149, 179)[0] > 200);
    });
}

TEST_CASE("Ray tracing views: a masked material without a ray color has no holes for the rays")
{
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device, nvrhi::Format::SRGBA8_UNORM, &TestMaterialShaders::Register);
        f.AddWall();
        const AssetId stripes = f.AddMaterial(
            "Stripes", MaterialBuilder(TestMaterialShaders::kStripes).Blend(MaterialBlendMode::Masked));
        f.AddInstance(f.AddMesh("Quad", MeshSource::Quad()), stripes, {0.0, 0.0, -2.0});
        const RayImages images(f);
        const std::uint32_t nearer = images.Count([&](std::uint32_t x, std::uint32_t y) {
            const Image::Pixel pixel = images.difference.At(x, y);
            return pixel[0] > 200 && pixel[2] < 50;
        });
        // Half of the quad, which has 128 x 128 pixels: the view does show a difference.
        CHECK(nearer > 8192 - 300);
        CHECK(nearer < 8192 + 300);
        CHECK(images.CountDifferentDistances() <= nearer + 20);
    });
}

TEST_CASE("Ray tracing views: the buffer of indices grows, and ranges are used again, while the rays read it")
{
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device);
        f.AddWall();
        const AssetId color = f.AddColor("Color", {0.9f, 0.4f, 0.1f});
        std::vector<AssetId> meshes;
        for (int i = 0; i < 16; ++i) // 24576 indices each one: more than the initial 262144.
        {
            CAPTURE(i);
            if (i % 5 == 4)
            {
                // Released with its object, and its range is for the next one.
                f.scene.assets.releasedMeshes.push_back(meshes[1]);
                std::erase_if(f.scene.meshes, [&](const renderer::MeshProxy& mesh) {
                    return mesh.mesh.m_value == meshes[1].m_value;
                });
                meshes.erase(meshes.begin() + 1);
            }
            MeshSource waves = MeshSource::Waves(64);
            for (MeshSource::Vertex& vertex : waves.vertices)
            {
                vertex.position.y *= 0.4f + 0.04f * static_cast<float>(i); // Each one with its shape.
            }
            meshes.push_back(f.AddMesh("Waves" + std::to_string(i), waves));
            f.AddInstance(meshes.back(), color, {-3.6 + 2.4 * (i % 4), 3.6 - 2.4 * (i / 4), -5.0}).world.m_rotation =
                Turn(0.1 * i);
            CheckSame(f, 65536, 6);
        }
    });
}

TEST_CASE("Ray tracing views: with a continuous level of detail only silhouettes differ")
{
    if (ReadSphere().empty())
    {
        MESSAGE("Skipped: this build has no cooked meshes (REALITY_BUILD_COOKER)");
        return;
    }
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device);
        const AssetId sphere = f.AddMesh("Sphere", ReadSphere());
        const AssetId color = f.AddColor("Color", {0.9f, 0.4f, 0.1f});
        f.AddInstance(sphere, color, {0.0, 0.0, -2.5}).materialCount = 2;
        f.scene.materials.push_back(color);
        CheckSame(f, 9000, 6);
        f.lod.Set(std::int32_t{-1});
        std::uint64_t previousTriangles = 0;
        for (const float maxError : {0.1f, 1.0f, 4.0f})
        {
            CAPTURE(maxError);
            f.maxError.Set(maxError);
            for (int i = 0; i < 4; ++i) // The counters arrive some frames later.
            {
                f.RenderBytes(SceneDebugView::Depth);
            }
            const std::uint64_t triangles = f.sceneRenderer->GetStats().triangles;
            CHECK((previousTriangles == 0 || triangles < previousTriangles)); // It has changed of detail.
            previousTriangles = triangles;

            const RayImages images(f);
            CHECK(images.CountDrawn() > 10000);
            // The silhouette may move as many pixels as the error, and one more for the samples.
            const int reach = static_cast<int>(std::ceil(maxError)) + 1;
            const std::uint32_t inside = images.Count([&](std::uint32_t x, std::uint32_t y) {
                if (!images.IsDifferent(x, y))
                {
                    return false;
                }
                const bool isDrawn = !Image::IsClose(images.raster.At(x, y), kBlack);
                for (int row = -reach; row <= reach; ++row)
                {
                    for (int column = -reach; column <= reach; ++column)
                    {
                        const auto otherX = static_cast<std::uint32_t>(static_cast<int>(x) + column);
                        const auto otherY = static_cast<std::uint32_t>(static_cast<int>(y) + row);
                        if (otherX < images.raster.width && otherY < images.raster.height
                            && isDrawn == Image::IsClose(images.raster.At(otherX, otherY), kBlack))
                        {
                            return false; // On the silhouette.
                        }
                    }
                }
                return true;
            });
            MESSAGE("error ", maxError, ": ", triangles, " triangles, ", images.CountDifferentDistances(),
                    " pixels differ, ", inside, " of them inside");
            CHECK(inside <= 4); // The sphere has bumps, whose ridges are silhouettes too.
        }
    });
}

TEST_CASE("Ray tracing views: an empty scene is black")
{
    RunWithRays([](rhi::Device& device) {
        RayFixture f(device);
        CHECK(f.Render(SceneDebugView::RayTracedBaseColor).CountDifferent(kBlack) == 0);
        CHECK(f.Render(SceneDebugView::RayTracedDifference).CountDifferent(kBlack) == 0);
    });
}

TEST_CASE("Ray tracing views: without ray tracing they are the final image, and it is said once")
{
    for (const char* const feature : {"", "RayQuery"})
    {
        CAPTURE(feature);
        const ScopedCVar enabled(kEnabled, std::string(feature) == "RayQuery");
        const ScopedCVar disabled(kDisabledFeatures, std::string(feature));
        RunValidated([](rhi::Device& device) {
            REQUIRE_FALSE(rhi::RayTracingSupport::IsEnabled(device.GetCaps()));
            RayFixture f(device);
            f.AddWall();
            f.AddInstance(f.AddMesh("Box", MeshSource::Box()), f.AddColor("Box", {0.9f, 0.1f, 0.1f}), {0.0, 0.0, -4.0});
            f.scene.directionalLights.emplace_back().illuminance = 3.0f;
            const std::vector<std::byte> image = f.RenderBytes(SceneDebugView::None);
            CHECK(f.sceneRenderer->GetStats().rayTracingMeshes == 0);
            const auto log = std::make_shared<MemoryLogSink>();
            const ScopedLogSink scopedLog(log);
            for (int i = 0; i < 2; ++i)
            {
                CHECK((f.RenderBytes(SceneDebugView::RayTracedBaseColor) == image));
                CHECK((f.RenderBytes(SceneDebugView::RayTracedDifference) == image));
            }
            CHECK(std::ranges::count_if(log->m_entries, [](const MemoryLogSink::Entry& entry) {
                      return entry.m_message.find("needs ray tracing") != std::string::npos;
                  }) == 1);
        });
    }
}
