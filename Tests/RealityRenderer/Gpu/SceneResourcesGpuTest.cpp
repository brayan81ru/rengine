// The assets on the GPU: the contents of the buffer of materials, and textures of every kind.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "SceneFixture.h"

#include "CoreMaterials.h"
#include "RendererContext.h"
#include "Resources/MaterialSamplers.h"
#include "Resources/SceneResources.h"
#include "ShaderTypes/MaterialBlockHeader.h"
#include "ShaderTypes/MaterialTextureReference.h"

#include <RealityCore/Formats/DdsHeaderDxt10.h>
#include <RealityCore/Material/MaterialLayout.h>
#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>

#include <doctest/doctest.h>

using namespace reality;
using core::AssetId;
using core::DxgiFormat;
using renderer::MaterialBlockHeader;
using renderer::MaterialTextureReference;

namespace
{

// The block of Core_PBR, as core::MaterialLayout places its values.
struct CorePbrBlock
{
    MaterialBlockHeader header;
    glm::vec4 baseColorFactor;
    float metallicFactor;
    float roughnessFactor;
    float reflectance;
    float normalScale;
    float occlusionStrength;
    glm::vec3 emissiveFactor;
    std::uint32_t baseColorTexture;
    std::uint32_t metallicRoughnessTexture;
    std::uint32_t normalTexture;
    std::uint32_t occlusionTexture;
    std::uint32_t emissiveTexture;
    std::uint32_t padding[3];
};
static_assert(sizeof(CorePbrBlock) == 96);

struct ResourcesFixture : SceneFixture
{
    explicit ResourcesFixture(rhi::Device& usedDevice)
        : SceneFixture(usedDevice)
        , bindingSets(usedDevice)
        , context{usedDevice, pipelines, *tables, samplers, bindingSets}
        , resources(renderer::SceneResources::Create(context, materials.registry, *materials.programs, materials.generated))
    {
        REQUIRE(resources);
    }

    void Apply()
    {
        CHECK(resources->Apply(scene.assets));
        resources->FinishReplacements();
        scene.assets.Clear();
    }

    CorePbrBlock Read(std::uint32_t block)
    {
        rhi::BufferReadback readback(device);
        commands->open();
        REQUIRE(readback.Record(*commands, *resources->GetMaterials().GetBuffer(),
                                nvrhi::BufferRange(std::uint64_t{block} * core::MaterialLayout::kBlockAlignment,
                                                   sizeof(CorePbrBlock))));
        commands->close();
        device.GetNvrhi().executeCommandList(commands);
        readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(device.WaitIdle());
        CorePbrBlock data;
        REQUIRE(readback.Read(std::as_writable_bytes(std::span(&data, 1))));
        return data;
    }

    CorePbrBlock Read(AssetId id) { return Read(resources->GetMaterials().Find(id).block); }

    CoreMaterials materials;
    rendercore::BindingSetCache bindingSets;
    renderer::RendererContext context;
    std::unique_ptr<renderer::SceneResources> resources;
};

} // namespace

TEST_CASE("SceneResources: the materials in the buffer, also after it grows and a block is used again")
{
    RunValidated([](rhi::Device& device) {
        ResourcesFixture f(device);
        const CorePbrBlock byDefault = f.Read(0);
        CHECK(byDefault.baseColorFactor == glm::vec4(0.5f, 0.5f, 0.5f, 1.0f));
        CHECK(byDefault.roughnessFactor == 0.5f);
        CHECK(byDefault.metallicFactor == 0.0f);
        CHECK(byDefault.reflectance == 0.5f);

        // What the file does not have is as in core::CorePbrMaterial.
        const AssetId empty = f.AddMaterial("Empty", MaterialBuilder());
        const AssetId texture = f.AddTexture("Bc1", TestTexture::Sample());
        const AssetId full = f.AddMaterial("Full", MaterialBuilder()
                                                       .Blend(core::MaterialBlendMode::Masked)
                                                       .TwoSided()
                                                       .Parameter("EmissiveFactor", {1.0f, 2.0f, 3.0f})
                                                       .Texture("BaseColorTexture", texture)
                                                       .Texture("EmissiveTexture", AssetId{12345}) // Not loaded.
                                                       .Texture("OcclusionTexture", texture,
                                                                core::MaterialFilter::Nearest, 1));
        f.Apply();
        const CorePbrBlock defaults = f.Read(empty);
        CHECK(defaults.baseColorFactor == glm::vec4(1.0f));
        CHECK(defaults.emissiveFactor == glm::vec3(0.0f));
        CHECK(defaults.metallicFactor == 1.0f);
        CHECK(defaults.roughnessFactor == 1.0f);
        CHECK(defaults.normalScale == 1.0f);
        CHECK(defaults.occlusionStrength == 1.0f);
        CHECK(defaults.reflectance == 0.5f);
        CHECK(defaults.header.alphaCutoff == 0.5f);
        CHECK(defaults.header.flags == 0);
        CHECK(defaults.header.shadingModel == 0);
        CHECK(defaults.baseColorTexture == 0);

        const CorePbrBlock data = f.Read(full);
        const renderer::GpuTexture* const gpuTexture = f.resources->GetTextures().Find(texture);
        REQUIRE(gpuTexture != nullptr);
        CHECK(data.emissiveFactor == glm::vec3(1.0f, 2.0f, 3.0f));
        CHECK(data.header.flags == (MaterialBlockHeader::kFlagMasked | MaterialBlockHeader::kFlagTwoSided));
        constexpr std::uint32_t kNearest = 9; // The sampler that repeats, with the filter Nearest.
        CHECK(data.baseColorTexture == MaterialTextureReference::Make(gpuTexture->index, kNearest, 0).value);
        CHECK(data.occlusionTexture == MaterialTextureReference::Make(gpuTexture->index, kNearest, 1).value);
        CHECK(data.emissiveTexture == 0);
        CHECK(data.normalTexture == 0);

        const auto addNumbered = [&](int number) {
            return f.AddMaterial("Numbered" + std::to_string(number),
                                 MaterialBuilder().Parameter("RoughnessFactor", {static_cast<float>(number)}));
        };
        std::vector<AssetId> ids;
        for (int i = 0; i < 700; ++i)
        {
            ids.push_back(addNumbered(i));
            if (i % 100 == 0)
            {
                f.Apply();
            }
        }
        f.Apply();
        for (const int i : {0, 1, 253, 254, 255, 256, 511, 512, 699})
        {
            CHECK(f.Read(ids[static_cast<std::size_t>(i)]).roughnessFactor == static_cast<float>(i));
        }
        CHECK(f.Read(0).roughnessFactor == 0.5f);
        CHECK(f.Read(full).emissiveFactor.y == 2.0f);

        // In the same frame, the block of the one that goes is for the one that comes.
        const std::uint32_t block = f.resources->GetMaterials().Find(ids[5]).block;
        f.scene.assets.releasedMaterials.push_back(ids[5]);
        const AssetId next = addNumbered(1000);
        f.Apply();
        CHECK(f.resources->GetMaterials().Find(next).block == block);
        CHECK(f.Read(block).roughnessFactor == 1000.0f);
    });
}

TEST_CASE("SceneResources: textures of each dimension, and materials only use those of 2D")
{
    RunValidated([](rhi::Device& device) {
        const ScopedCVar retained("r.Upload.MaxRetainedMemory", std::int32_t{0}); // Submits after each one.
        ResourcesFixture f(device);
        core::DdsFileHeader cube = TestTexture::Header(DxgiFormat::R8G8B8A8Unorm, 4, 4, 3);
        cube.m_headerDxt10.m_miscFlag = core::DdsHeaderDxt10::kMiscTextureCube;
        core::DdsFileHeader cubes = cube;
        cubes.m_headerDxt10.m_arraySize = 2;
        core::DdsFileHeader array = TestTexture::Header(DxgiFormat::R8G8B8A8Unorm, 4, 4);
        array.m_headerDxt10.m_arraySize = 3;
        core::DdsFileHeader volume = TestTexture::Header(DxgiFormat::R8G8B8A8Unorm, 4, 4);
        volume.m_header.m_depth = 2;
        volume.m_header.m_flags |= 0x800000; // DDSD_DEPTH
        volume.m_headerDxt10.m_resourceDimension = 4; // Texture3D

        constexpr std::size_t kMipChain = (16 + 4 + 1) * 4;
        using nvrhi::TextureDimension;
        const std::array<std::pair<AssetId, TextureDimension>, 5> textures{
            std::pair{f.AddTexture("Flat", TestTexture::Sample()), TextureDimension::Texture2D},
            std::pair{f.AddTexture("Cube", TestTexture::Build(cube, 6 * kMipChain)), TextureDimension::TextureCube},
            std::pair{f.AddTexture("Cubes", TestTexture::Build(cubes, 12 * kMipChain)),
                      TextureDimension::TextureCubeArray},
            std::pair{f.AddTexture("Array", TestTexture::Build(array, 3 * 64)), TextureDimension::Texture2DArray},
            std::pair{f.AddTexture("Volume", TestTexture::Build(volume, 2 * 64)), TextureDimension::Texture3D}};
        const AssetId material = f.AddMaterial("Material", MaterialBuilder()
                                                               .Texture("BaseColorTexture", textures[1].first)
                                                               .Texture("NormalTexture", textures[0].first));
        f.Apply();
        std::uint64_t previous = 0;
        for (const auto& [id, dimension] : textures)
        {
            const renderer::GpuTexture* const texture = f.resources->GetTextures().Find(id);
            REQUIRE(texture != nullptr);
            CHECK(texture->texture->getDesc().dimension == dimension);
            CHECK(texture->index != rhi::BindlessTextureIndex::Invalid);
            CHECK(texture->serial > previous);
            previous = texture->serial;
        }
        CHECK(f.Read(material).baseColorTexture == 0);
        CHECK(f.Read(material).normalTexture != 0);

        f.scene.assets.releasedMaterials.push_back(material);
        f.scene.assets.releasedTextures.push_back(textures[0].first);
        f.AddTexture("Flat", TestTexture::Sample());
        f.Apply();
        REQUIRE(f.resources->GetTextures().Find(textures[0].first) != nullptr);
        CHECK(f.resources->GetTextures().Find(textures[0].first)->serial > previous);
        CHECK(f.resources->GetTextures().GetCount() == 5);
    });
}
