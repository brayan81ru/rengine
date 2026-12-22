// The whole SceneRenderer: what its debug views show, with synchronization validation.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "SceneFixture.h"

#include <RealityCore/Math/Exposure.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>
#include <RealityRenderer/Renderer/SceneRenderer.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;
using renderer::SceneRenderer;
using Texel = std::array<std::uint8_t, 4>;

namespace
{

// The frames of a SceneRenderer, read back.
struct RendererFixture : SceneFixture
{
    explicit RendererFixture(rhi::Device& usedDevice, nvrhi::Format format = nvrhi::Format::SRGBA8_UNORM,
                             std::uint32_t outputSize = 64)
        : SceneFixture(usedDevice)
        , target(CreateTarget({outputSize, outputSize}, format))
        , sceneRenderer(SceneRenderer::Create(usedDevice, pipelines, *tables, samplers, format))
    {
        REQUIRE(target);
        REQUIRE(sceneRenderer);
    }

    Image Render(SceneDebugView view)
    {
        const ScopedCVar debugView("r.Debug.View", static_cast<std::int32_t>(view));
        std::vector<std::vector<std::byte>> readbacks;
        RunFrame([&] { CHECK(sceneRenderer->ApplyAssets(scene.assets)); },
                 [&](rendercore::RenderGraph& frame) {
                     CHECK(sceneRenderer->AddPasses(frame, scene, frame.ImportTexture("Output", *target)));
                 },
                 std::span(std::addressof(target), 1), readbacks);
        scene.assets.Clear();
        return {target->getDesc().width, target->getDesc().height, std::move(readbacks[0])};
    }

    nvrhi::TextureHandle target;
    std::unique_ptr<SceneRenderer> sceneRenderer;
};

int ToCode(float value)
{
    return static_cast<int>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

int ToSrgbCode(float value)
{
    return ToCode(value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f);
}

Image::Pixel Gray(float value)
{
    const int code = ToCode(value);
    return {code, code, code, 255};
}

Image::Pixel Color(const glm::vec3& color)
{
    return {ToSrgbCode(color.r), ToSrgbCode(color.g), ToSrgbCode(color.b), 255};
}

Image::Pixel Normal(const glm::vec3& normal)
{
    const glm::vec3 value = glm::normalize(normal) * 0.5f + 0.5f;
    return {ToCode(value.x), ToCode(value.y), ToCode(value.z), 255};
}

constexpr Image::Pixel kBlack{0, 0, 0, 255};

// What the bytes of a texture of normals mean, in the space of the tangent.
glm::vec3 DecodeNormalMap(int x, int y)
{
    const glm::vec2 xy(static_cast<float>(x) / 255.0f * 2.0f - 1.0f, static_cast<float>(y) / 255.0f * 2.0f - 1.0f);
    return {xy, std::sqrt(1.0f - glm::dot(xy, xy))};
}

// A quad that fills the image, with a material that uses everything.
void AddKnownScene(RendererFixture& f)
{
    const Texel color{255, 128, 64, 255};
    const Texel metallicRoughness{0, 204, 102, 255};
    const Texel normal{180, 90, 0, 255};
    const std::array<Texel, 2> occlusion{Texel{51, 0, 0, 255}, Texel{255, 0, 0, 255}};
    const AssetId colorId = f.AddTexture("Color", 1, 1, std::span(&color, 1));
    const AssetId metallicRoughnessId = f.AddTexture("MetallicRoughness", 1, 1, std::span(&metallicRoughness, 1));
    const AssetId normalId = f.AddTexture("Normal", 1, 1, std::span(&normal, 1));
    const AssetId occlusionId = f.AddTexture("Occlusion", 2, 1, occlusion);
    const AssetId material = f.AddMaterial(
        "Known", MaterialBuilder()
                     .Parameter("BaseColorFactor", {0.8f, 0.4f, 1.0f, 1.0f})
                     .Parameter("EmissiveFactor", {500.0f, 100.0f, 1.0e9f})
                     .Parameter("MetallicFactor", {0.5f})
                     .Parameter("NormalScale", {0.75f})
                     .Parameter("OcclusionStrength", {0.5f})
                     .Parameter("RoughnessFactor", {0.7f})
                     .Texture("BaseColorTexture", colorId)
                     .Texture("MetallicRoughnessTexture", metallicRoughnessId)
                     .Texture("NormalTexture", normalId, core::MaterialFilter::Linear)
                     // The first texel, by the second set.
                     .Texture("OcclusionTexture", occlusionId, core::MaterialFilter::Nearest, 1));
    MeshSource quad = MeshSource::Quad();
    quad.texCoords1.assign(4, glm::vec2(0.25f, 0.5f));
    quad.colors.assign(4, glm::u8vec4(255, 128, 255, 255));
    for (MeshSource::Vertex& vertex : quad.vertices)
    {
        vertex.texCoord.x = vertex.texCoord.x * 0.5f + 0.5f; // Only the second texel of the occlusion.
    }
    f.AddInstance(f.AddMesh("Quad", quad), material, {0.0, 0.0, -1.0});
    f.scene.camera->ev100 = 10.0f;
}

void CheckKnownScene(RendererFixture& f)
{
    const auto check = [&](SceneDebugView view, const Image::Pixel& expected) {
        const Image image = f.Render(view);
        const Image::Pixel center = image.At(image.width / 2, image.height / 2);
        INFO("view ", static_cast<int>(view), ": ", center[0], " ", center[1], " ", center[2], " instead of ",
             expected[0], " ", expected[1], " ", expected[2]);
        CHECK(image.CountDifferent(expected) == 0);
    };
    const glm::vec3 baseColor(0.8f, 0.4f * 128.0f / 255.0f * 128.0f / 255.0f, 64.0f / 255.0f);
    const float exposure = core::Exposure::ToExposure(10.0f);
    const glm::vec3 normal = DecodeNormalMap(180, 90) * glm::vec3(0.75f, 0.75f, 1.0f);
    check(SceneDebugView::BaseColor, Color(baseColor));
    check(SceneDebugView::Normal, Normal(normal));
    check(SceneDebugView::Roughness, Gray(0.7f * 204.0f / 255.0f));
    check(SceneDebugView::Metallic, Gray(0.5f * 102.0f / 255.0f));
    check(SceneDebugView::Reflectance, Gray(0.5f));
    check(SceneDebugView::Occlusion, Gray(0.5f + 0.5f * 51.0f / 255.0f));
    check(SceneDebugView::Emissive, Color(glm::vec3(500.0f, 100.0f, 1.0e9f) * exposure));
    check(SceneDebugView::Depth, Gray(SceneFixture::kNear / 1.0f));
    // Until there is lighting.
    check(SceneDebugView::None, Color(baseColor));
}

} // namespace

TEST_CASE("G-buffer: each view shows its channel within one code")
{
    RunValidated([](rhi::Device& device) {
        for (const nvrhi::Format format : {nvrhi::Format::SRGBA8_UNORM, nvrhi::Format::RGBA8_UNORM})
        {
            CAPTURE(nvrhi::getFormatInfo(format).name);
            RendererFixture f(device, format);
            AddKnownScene(f);
            CheckKnownScene(f);
            const renderer::SceneRendererStats& stats = f.sceneRenderer->GetStats();
            CHECK(stats == renderer::SceneRendererStats{1, 0, 1, 2, 1, 1, 4});
        }
    });
}

TEST_CASE("G-buffer: the same without memory shared between transient resources, and in an output of another size")
{
    RunValidated([](rhi::Device& device) {
        const ScopedCVar aliasing("r.RDG.TransientAliasing", false);
        RendererFixture f(device, nvrhi::Format::SRGBA8_UNORM, 100);
        AddKnownScene(f);
        CheckKnownScene(f);
    });
}

TEST_CASE("G-buffer: through the holes of a masked material there is what is behind")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        const std::array<Texel, 2> texels{Texel{255, 255, 255, 100}, Texel{255, 255, 255, 200}};
        const AssetId alpha = f.AddTexture("Alpha", 2, 1, texels);
        const AssetId masked = f.AddMaterial("Masked", MaterialBuilder()
                                                           .Blend(core::MaterialBlendMode::Masked)
                                                           .Parameter("BaseColorFactor", {1.0f, 0.0f, 0.0f, 1.0f})
                                                           .Texture("BaseColorTexture", alpha));
        const AssetId wall =
            f.AddMaterial("Wall", MaterialBuilder().Parameter("BaseColorFactor", {0.0f, 1.0f, 0.0f, 1.0f}));
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        f.AddInstance(quad, masked, {0.0, 0.0, -1.0});

        // Alone: nothing in the hole.
        const auto check = [&](SceneDebugView view, const Image::Pixel& hole, const Image::Pixel& solid) {
            const Image image = f.Render(view);
            std::uint32_t wrong = 0;
            for (std::uint32_t y = 0; y < image.height; ++y)
            {
                for (std::uint32_t x = 0; x < image.width; ++x)
                {
                    wrong += Image::IsClose(image.At(x, y), x < image.width / 2 ? hole : solid) ? 0u : 1u;
                }
            }
            CAPTURE(static_cast<int>(view));
            CHECK(wrong == 0);
        };
        check(SceneDebugView::BaseColor, kBlack, {255, 0, 0, 255});
        check(SceneDebugView::Depth, kBlack, Gray(0.5f));

        f.AddInstance(quad, wall, {0.0, 0.0, -2.0}).world.m_scale = glm::dvec3(2.0);
        check(SceneDebugView::BaseColor, {0, 255, 0, 255}, {255, 0, 0, 255});
        check(SceneDebugView::Depth, Gray(0.25f), Gray(0.5f));
    });
}

TEST_CASE("G-buffer: back faces are drawn only with two-sided materials, with the normal towards the camera")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        const AssetId oneSided = f.AddMaterial("OneSided", MaterialBuilder());
        const AssetId twoSided = f.AddMaterial("TwoSided", MaterialBuilder().TwoSided());
        const glm::dquat turned = glm::angleAxis(glm::radians(180.0), glm::dvec3(0.0, 1.0, 0.0));
        f.AddInstance(quad, oneSided, {0.0, 0.0, -1.0});
        const Image::Pixel front = Normal({0.0f, 0.0f, 1.0f});
        for (const double mirror : {1.0, -1.0})
        {
            CAPTURE(mirror);
            renderer::MeshProxy& proxy = f.scene.meshes[0];
            proxy.world.m_scale = glm::dvec3(mirror, 1.0, 1.0);

            proxy.world.m_rotation = glm::dquat::wxyz(1.0, 0.0, 0.0, 0.0);
            f.scene.materials[0] = oneSided;
            CHECK(f.Render(SceneDebugView::Normal).CountDifferent(front) == 0);
            f.scene.materials[0] = twoSided;
            CHECK(f.Render(SceneDebugView::Normal).CountDifferent(front) == 0);

            proxy.world.m_rotation = turned;
            f.scene.materials[0] = oneSided;
            CHECK(f.Render(SceneDebugView::Normal).CountDifferent(kBlack) == 0);
            f.scene.materials[0] = twoSided;
            CHECK(f.Render(SceneDebugView::Normal).CountDifferent(front) == 0);
        }
    });
}

TEST_CASE("G-buffer: the normal map of a mirrored mesh is mirrored, and that of a back face is seen from behind")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        const Texel texel{200, 160, 0, 255};
        const AssetId normals = f.AddTexture("Normals", 1, 1, std::span(&texel, 1));
        const AssetId material =
            f.AddMaterial("Bumpy", MaterialBuilder().TwoSided().Texture("NormalTexture", normals));
        MeshSource leftHanded = MeshSource::Quad();
        for (MeshSource::Vertex& vertex : leftHanded.vertices)
        {
            vertex.tangent.w = -1.0f;
        }
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        const AssetId leftQuad = f.AddMesh("LeftQuad", leftHanded);
        renderer::MeshProxy& proxy = f.AddInstance(quad, material, {0.0, 0.0, -1.0});
        const glm::vec3 local = DecodeNormalMap(200, 160);

        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(Normal(local)) == 0);
        proxy.world.m_scale = {-1.0, 1.0, 1.0};
        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(Normal(local * glm::vec3(-1.0f, 1.0f, 1.0f))) == 0);
        proxy.world.m_scale = {1.0, -1.0, 1.0};
        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(Normal(local * glm::vec3(1.0f, -1.0f, 1.0f))) == 0);
        proxy.world.m_scale = {-1.0, -1.0, 1.0};
        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(Normal(local * glm::vec3(-1.0f, -1.0f, 1.0f))) == 0);

        // The bitangent of the file points down.
        proxy.world.m_scale = glm::dvec3(1.0);
        proxy.mesh = leftQuad;
        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(Normal(local * glm::vec3(1.0f, -1.0f, 1.0f))) == 0);

        // Turned around Y: the surface goes to (-x, y, -z), and its other side is the opposite.
        proxy.mesh = quad;
        proxy.world.m_rotation = glm::angleAxis(glm::radians(180.0), glm::dvec3(0.0, 1.0, 0.0));
        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(Normal(local * glm::vec3(1.0f, -1.0f, 1.0f))) == 0);
    });
}

TEST_CASE("G-buffer: an odd number of 16-bit indices")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        MeshSource triangle = MeshSource::Quad();
        triangle.indices = {0, 1, 2};
        MeshSource fan = MeshSource::Quad();
        fan.indices = {0, 1, 2, 0, 2, 3, 0, 2, 3};
        const AssetId triangleId = f.AddMesh("Triangle", triangle);
        const AssetId fanId = f.AddMesh("Fan", fan);
        renderer::MeshProxy& proxy = f.AddInstance(triangleId, AssetId{}, {0.0, 0.0, -1.0});

        // The lower right half, with the default material.
        const Image image = f.Render(SceneDebugView::BaseColor);
        const Image::Pixel gray = Color(glm::vec3(0.5f));
        std::uint32_t wrong = 0;
        for (std::uint32_t y = 0; y < image.height; ++y)
        {
            for (std::uint32_t x = 0; x < image.width; ++x)
            {
                const std::uint32_t diagonal = image.height - 1 - y;
                if (x != diagonal)
                {
                    wrong += Image::IsClose(image.At(x, y), x > diagonal ? gray : kBlack) ? 0u : 1u;
                }
            }
        }
        CHECK(wrong == 0);

        proxy.mesh = fanId;
        CHECK(f.Render(SceneDebugView::BaseColor).CountDifferent(gray) == 0);
    });
}

TEST_CASE("G-buffer: at 1000 km the image is the one at the origin")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        const AssetId waves = f.AddMesh("Waves", MeshSource::Waves(40));
        const AssetId material = f.AddMaterial("Shiny", MaterialBuilder().TwoSided());
        f.AddInstance(waves, material, {0.125, 0.0, -1.5}).world.m_rotation =
            glm::angleAxis(0.6, glm::normalize(glm::dvec3(1.0, 1.0, 0.25)));
        f.AddInstance(waves, material, {-0.5, 0.25, -2.0}).world.m_rotation =
            glm::angleAxis(-0.8, glm::normalize(glm::dvec3(0.0, 1.0, 0.5)));
        f.scene.camera->rotation = glm::angleAxis(0.1, glm::dvec3(0.0, 1.0, 0.0));

        // Multiples of 1/1024 m, so that the positions are exact in both places, with a camera that moves.
        const glm::dvec3 offset(1.0e6, 1.0e6, -1.0e6);
        const auto move = [&](const glm::dvec3& distance) {
            f.scene.camera->position += distance;
            for (renderer::MeshProxy& mesh : f.scene.meshes)
            {
                mesh.world.m_position += distance;
            }
        };
        for (int step = 0; step < 4; ++step)
        {
            CAPTURE(step);
            for (const SceneDebugView view : {SceneDebugView::Depth, SceneDebugView::Normal})
            {
                const Image atOrigin = f.Render(view);
                move(offset);
                const Image atDistance = f.Render(view);
                move(-offset);
                CHECK(atOrigin.CountDifferent(kBlack) > 500);
                CHECK(atOrigin.bytes == atDistance.bytes);
            }
            f.scene.camera->position += glm::dvec3(1.0 / 1024.0, 3.0 / 1024.0, 0.0);
        }
    });
}

TEST_CASE("SceneRenderer: without a camera it declares nothing, and empty scenes are black")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        CHECK(f.Render(SceneDebugView::Normal).CountDifferent(kBlack) == 0);
        const std::optional<renderer::CameraProxy> camera = f.scene.camera;
        f.scene.camera.reset();
        f.graph.Reset();
        const rendercore::RdgTextureId output = f.graph.ImportTexture("Output", *f.target);
        CHECK_FALSE(f.sceneRenderer->AddPasses(f.graph, f.scene, output));
        CHECK(f.graph.GetPasses().empty());
        f.graph.Reset();
        f.scene.camera = camera;
        CHECK(f.Render(SceneDebugView::None).CountDifferent(kBlack) == 0);
    });
}

TEST_CASE("SceneRenderer: assets change while they are drawn, and there is room for many instances")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device);
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        const auto addMaterial = [&](float red) {
            return f.AddMaterial("Red", MaterialBuilder().Parameter("BaseColorFactor", {red, 0.0f, 0.0f, 1.0f}));
        };
        AssetId material = addMaterial(1.0f);
        f.AddInstance(quad, material, {0.0, 0.0, -1.0});
        CHECK(f.Render(SceneDebugView::BaseColor).CountDifferent({255, 0, 0, 255}) == 0);
        for (int frame = 1; frame < 8; ++frame)
        {
            // Released and loaded again in the same frame, with another content.
            const float red = 1.0f / static_cast<float>(frame);
            f.scene.assets.releasedMaterials.push_back(material);
            f.scene.assets.releasedMeshes.push_back(quad);
            material = addMaterial(red);
            f.AddMesh("Quad", MeshSource::Quad());
            CHECK(f.Render(SceneDebugView::BaseColor).CountDifferent(Color({red, 0.0f, 0.0f})) == 0);
        }
        CHECK(f.sceneRenderer->GetStats().loadedMaterials == 1);
        CHECK(f.sceneRenderer->GetStats().loadedMeshes == 1);

        // Behind the first one, more than the initial capacity and with more materials than it had.
        for (int i = 0; i < 3000; ++i)
        {
            AssetId other = material;
            if (i % 10 == 0)
            {
                other = f.AddMaterial("Other" + std::to_string(i),
                                      MaterialBuilder().Parameter("BaseColorFactor", {0.0f, 1.0f, 0.0f, 1.0f}));
            }
            f.AddInstance(quad, other, {0.0, 0.0, -2.0 - 0.001 * i});
        }
        // The last one, in front of all.
        const AssetId last =
            f.AddMaterial("Last", MaterialBuilder().Parameter("BaseColorFactor", {0.0f, 0.0f, 1.0f, 1.0f}));
        f.AddInstance(quad, last, {0.0, 0.0, -0.75});
        CHECK(f.Render(SceneDebugView::BaseColor).CountDifferent({0, 0, 255, 255}) == 0);
        CHECK(f.sceneRenderer->GetStats().draws == 3002);
        CHECK(f.sceneRenderer->GetStats().loadedMaterials == 302);
    });
}
