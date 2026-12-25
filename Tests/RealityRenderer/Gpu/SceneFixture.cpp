#include "SceneFixture.h"

#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>

#include <doctest/doctest.h>

#include <chrono>
#include <cstring>

using namespace reality;
using core::AssetId;
using core::AssetType;

namespace
{

rendercore::PipelineLibrary MakePipelines(rhi::Device& device, rendercore::ShaderLibrary& shaders,
                                          core::ThreadPool* workers)
{
    if (workers != nullptr)
    {
        return rendercore::PipelineLibrary(device, shaders, *workers);
    }
    return rendercore::PipelineLibrary(device, shaders);
}

} // namespace

SceneFixture::SceneFixture(rhi::Device& usedDevice, std::uint32_t size, core::ThreadPool* pipelineWorkers)
    : device(usedDevice)
    , frames(usedDevice)
    , tables(rhi::BindlessTables::Create(usedDevice))
    , samplers(usedDevice)
    , directory(REALITY_SHADER_OUTPUT_DIR)
    , generated(directory, std::string(core::GeneratedMaterialShader::kPathPrefix))
    , shaders(usedDevice, generated)
    , pipelines(MakePipelines(usedDevice, shaders, pipelineWorkers))
    , pool(usedDevice)
    , executor(usedDevice, pool)
    , commands(usedDevice.GetNvrhi().createCommandList())
{
    REQUIRE(tables);
    renderer::CameraProxy& camera = scene.camera.emplace();
    camera.nearPlane = kNear;
    camera.projection = glm::mat4(0.0f);
    camera.projection[0][0] = camera.projection[1][1] = 1.0f;
    camera.projection[2][3] = -1.0f;
    camera.projection[3][2] = kNear;
    camera.extent = {size, size};
}

AssetId SceneFixture::AddMesh(const std::string& name, const MeshSource& mesh)
{
    return AddMesh(name, mesh.Build());
}

AssetId SceneFixture::AddMesh(const std::string& name, const std::vector<std::byte>& file)
{
    const AssetId id = source.Add({name + ".rmesh", AssetType::Mesh, file, 0, {}});
    const auto handle = loader.Load<core::MeshView>(id);
    loader.Wait(handle);
    REQUIRE(handle.Get() != nullptr);
    scene.assets.loadedMeshes.push_back(handle);
    return id;
}

AssetId SceneFixture::AddMaterial(const std::string& name, const MaterialBuilder& material)
{
    const AssetId id = source.Add({name + ".rmat", AssetType::Material, material.Build(), 0, {}});
    const auto handle = loader.Load<core::MaterialView>(id);
    loader.Wait(handle);
    REQUIRE(handle.Get() != nullptr);
    scene.assets.loadedMaterials.push_back(handle);
    return id;
}

AssetId SceneFixture::AddTexture(const std::string& name, const std::vector<std::byte>& file)
{
    const AssetId id = source.Add({name + ".dds", AssetType::Texture, file, 0, {}});
    const auto handle = loader.Load<core::TextureView>(id);
    loader.Wait(handle);
    REQUIRE(handle.Get() != nullptr);
    scene.assets.loadedTextures.push_back(handle);
    return id;
}

AssetId SceneFixture::AddTexture(const std::string& name, std::uint32_t width, std::uint32_t height,
                                 std::span<const std::array<std::uint8_t, 4>> texels)
{
    REQUIRE(texels.size() == std::size_t{width} * height);
    std::vector<std::byte> file =
        TestTexture::Build(TestTexture::Header(core::DxgiFormat::R8G8B8A8Unorm, width, height), texels.size_bytes());
    std::memcpy(file.data() + sizeof(core::DdsFileHeader), texels.data(), texels.size_bytes());
    return AddTexture(name, file);
}

renderer::MeshProxy& SceneFixture::AddInstance(AssetId mesh, AssetId material, const glm::dvec3& position)
{
    renderer::MeshProxy& proxy = scene.meshes.emplace_back();
    proxy.world.m_position = position;
    proxy.localBounds = core::Aabb(glm::vec3(-1.0f), glm::vec3(1.0f));
    proxy.mesh = mesh;
    proxy.firstMaterial = static_cast<std::uint32_t>(scene.materials.size());
    proxy.materialCount = 1;
    proxy.objectId = nextObjectId++;
    scene.materials.push_back(material);
    return proxy;
}

nvrhi::TextureHandle SceneFixture::CreateTarget(rhi::Extent2D extent, nvrhi::Format format) const
{
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(format);
    nvrhi::TextureDesc desc;
    desc.width = extent.width;
    desc.height = extent.height;
    desc.format = format;
    desc.isRenderTarget = !info.hasDepth;
    desc.debugName = "Target";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::CopySource);
    return device.GetNvrhi().createTexture(desc);
}

void SceneFixture::RunFrame(const std::function<void()>& prepare,
                            const std::function<void(rendercore::RenderGraph&)>& declare,
                            std::span<const nvrhi::TextureHandle> targets,
                            std::vector<std::vector<std::byte>>& readbacks)
{
    REQUIRE(frames.Begin());
    tables->BeginFrame(frames);
    pipelines.Update();
    if (prepare)
    {
        prepare();
    }
    const auto start = std::chrono::steady_clock::now();
    graph.Reset();
    declare(graph);
    compiler.Compile(graph, rendercore::RdgCompileOptions::FromCVars(), compiled);
    commands->open();
    REQUIRE(usedExecutor->Execute(graph, compiled, *commands));
    cpuMilliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::vector<std::unique_ptr<rhi::TextureReadback>> copies;
    for (const nvrhi::TextureHandle& target : targets)
    {
        copies.push_back(std::make_unique<rhi::TextureReadback>(device));
        REQUIRE(copies.back()->Record(*commands, *target));
    }
    commands->close();
    device.GetNvrhi().executeCommandList(commands);
    for (const auto& copy : copies)
    {
        copy->MarkSubmitted(nvrhi::CommandQueue::Graphics);
    }
    frames.End();
    REQUIRE(device.WaitIdle());
    readbacks.clear();
    for (const auto& copy : copies)
    {
        std::vector<std::byte>& bytes =
            readbacks.emplace_back(static_cast<std::size_t>(copy->GetLayout().GetByteSize()));
        REQUIRE(copy->Read(bytes));
    }
}
