#include "TestAssets.h"

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/ManifestSection.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialSection.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshVertexAttributes.h>
#include <RealityCore/Formats/MeshVertexColor.h>
#include <RealityCore/Formats/MeshVertexPosition.h>
#include <RealityCore/Formats/MeshVertexTexCoord.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <cstring>

using namespace reality::core;

namespace
{

FileString Append(std::string& strings, std::string_view text)
{
    const FileString result{static_cast<std::uint32_t>(strings.size()), static_cast<std::uint32_t>(text.size())};
    strings += text;
    return result;
}

void SetStrings(AssetImage& image, std::uint32_t type, const std::string& strings)
{
    if (!strings.empty())
    {
        image.Set(type, 0, 1, std::as_bytes(std::span(strings.data(), strings.size())));
    }
}

} // namespace

TestMesh::TestMesh()
{
    MeshMaterialSlot first;
    first.m_material = AssetId::FromPath("Props/Box/Painted.rmat");
    first.m_name = Append(strings, "Painted");
    MeshMaterialSlot second; // The default material, without name.
    slots = {first, second};

    lods = {MeshLod{4, 6, 0, 2, 0.0f}, MeshLod{3, 3, 2, 1, 0.5f}};
    MeshSubmesh submesh;
    submesh.m_indexCount = 3;
    submesh.m_boundsMax[0] = 1.0f;
    submeshes = {submesh, submesh, submesh};
    submeshes[1].m_firstIndex = 3;
    submeshes[1].m_materialSlot = 1;
}

AssetImage TestMesh::MakeImage() const
{
    AssetImage image;
    MeshInfo info;
    info.m_boundsMax[0] = info.m_boundsMax[1] = 1.0f;
    image.SetArray(MeshSection::Info, std::vector<MeshInfo>{info});
    image.SetArray(MeshSection::MaterialSlots, slots);
    image.SetArray(MeshSection::Lods, lods);
    image.SetArray(MeshSection::Submeshes, submeshes);
    SetStrings(image, static_cast<std::uint32_t>(MeshSection::Strings), strings);
    for (std::uint32_t lod = 0; lod < lods.size(); ++lod)
    {
        const std::size_t vertices = lods[lod].m_vertexCount;
        image.SetArray(MeshSection::Positions, std::vector<MeshVertexPosition>(vertices), lod);
        image.SetArray(MeshSection::Attributes, std::vector<MeshVertexAttributes>(vertices), lod);
        image.SetArray(MeshSection::TexCoords1, std::vector<MeshVertexTexCoord>(vertices), lod);
        image.SetArray(MeshSection::Colors, std::vector<MeshVertexColor>(vertices), lod);
        std::vector<std::uint16_t> indices;
        for (std::uint32_t i = 0; i < lods[lod].m_indexCount; ++i)
        {
            indices.push_back(static_cast<std::uint16_t>(i % std::max(lods[lod].m_vertexCount, 1u)));
        }
        image.SetArray(MeshSection::Indices, indices, lod);
    }
    return image;
}

std::vector<std::byte> TestMesh::Build() const
{
    return Build(MakeImage());
}

std::vector<std::byte> TestMesh::Build(const AssetImage& image)
{
    return image.Build(MeshFormat::kMagic, MeshFormat::kVersion);
}

TestMaterial::TestMaterial()
{
    info.m_shader = Append(strings, "Core_PBR");
    info.m_flags = MaterialInfo::kFlagTwoSided;

    MaterialParameter color;
    color.m_name = Append(strings, "BaseColorFactor");
    color.m_type = MaterialParameterType::Float4;
    color.m_value[0] = 0.5f;
    color.m_value[3] = 1.0f;
    MaterialParameter metallic;
    metallic.m_name = Append(strings, "MetallicFactor");
    metallic.m_value[0] = 1.0f;
    parameters = {color, metallic};

    MaterialTexture base;
    base.m_texture = AssetId::FromPath("Props/Box/Wood.dds");
    base.m_name = Append(strings, "BaseColorTexture");
    MaterialTexture normal = base;
    normal.m_name = Append(strings, "NormalTexture");
    normal.m_texCoordSet = 1;
    textures = {base, normal};
}

AssetImage TestMaterial::MakeImage() const
{
    AssetImage image;
    image.SetArray(MaterialSection::Info, std::vector<MaterialInfo>{info});
    if (!parameters.empty())
    {
        image.SetArray(MaterialSection::Parameters, parameters);
    }
    if (!textures.empty())
    {
        image.SetArray(MaterialSection::Textures, textures);
    }
    SetStrings(image, static_cast<std::uint32_t>(MaterialSection::Strings), strings);
    if (parent != AssetId{})
    {
        image.SetArray(MaterialSection::Parent, std::vector<AssetId>{parent});
    }
    if (!options.empty())
    {
        image.SetArray(MaterialSection::Options, options);
    }
    return image;
}

std::vector<std::byte> TestMaterial::Build() const
{
    return Build(MakeImage());
}

std::vector<std::byte> TestMaterial::Build(const AssetImage& image)
{
    return image.Build(MaterialFormat::kMagic, MaterialFormat::kVersion);
}

TestManifest::TestManifest(const std::vector<Asset>& assets)
{
    std::vector<const Asset*> sorted;
    for (const Asset& asset : assets)
    {
        sorted.push_back(&asset);
    }
    std::sort(sorted.begin(), sorted.end(), [](const Asset* a, const Asset* b) {
        return AssetId::FromPath(a->path) < AssetId::FromPath(b->path);
    });
    for (const Asset* asset : sorted)
    {
        ManifestEntry entry;
        entry.m_id = AssetId::FromPath(asset->path);
        entry.m_fileSize = asset->bytes.size();
        entry.m_contentHash = Fnv1a64::Hash(std::span<const std::byte>(asset->bytes));
        entry.m_path = Append(strings, asset->path);
        entry.m_type = asset->type;
        entry.m_firstDependency = static_cast<std::uint32_t>(dependencies.size());
        entry.m_dependencyCount = static_cast<std::uint32_t>(asset->dependencies.size());
        std::vector<AssetId> ids;
        for (const std::string& dependency : asset->dependencies)
        {
            ids.push_back(AssetId::FromPath(dependency));
        }
        std::sort(ids.begin(), ids.end());
        dependencies.insert(dependencies.end(), ids.begin(), ids.end());
        entries.push_back(entry);
    }
}

AssetImage TestManifest::MakeImage() const
{
    AssetImage image;
    image.SetArray(ManifestSection::Entries, entries);
    if (!dependencies.empty())
    {
        image.SetArray(ManifestSection::Dependencies, dependencies);
    }
    SetStrings(image, static_cast<std::uint32_t>(ManifestSection::Strings), strings);
    return image;
}

std::vector<std::byte> TestManifest::Build() const
{
    return Build(MakeImage());
}

std::vector<std::byte> TestManifest::Build(const AssetImage& image)
{
    return image.Build(ManifestFormat::kMagic, ManifestFormat::kVersion);
}

std::vector<TestManifest::Asset> TestManifest::SampleAssets()
{
    return {
        {"Props/Box.rmesh", AssetType::Mesh, TestMesh().Build(), {"Props/Box/Painted.rmat"}},
        {"Props/Box/Painted.rmat", AssetType::Material, TestMaterial().Build(), {"Props/Box/Wood.dds"}},
        {"Props/Box/Wood.dds", AssetType::Texture, TestTexture::Sample(), {}},
    };
}

std::vector<std::byte> TestTexture::Build(const DdsFileHeader& header, std::size_t texelBytes)
{
    std::vector<std::byte> file(sizeof(header) + texelBytes);
    std::memcpy(file.data(), &header, sizeof(header));
    for (std::size_t i = 0; i < texelBytes; ++i)
    {
        file[sizeof(header) + i] = static_cast<std::byte>(i % 251);
    }
    return file;
}

DdsFileHeader TestTexture::Header(DxgiFormat format, std::uint32_t width, std::uint32_t height,
                                  std::uint32_t mipCount)
{
    DdsFileHeader header;
    header.m_header.m_width = width;
    header.m_header.m_height = height;
    header.m_header.m_mipCount = mipCount;
    header.m_headerDxt10.m_format = format;
    return header;
}

std::vector<std::byte> TestTexture::Sample()
{
    // 8 x 8: 4 blocks, then 1 block for each of the mips of 4, 2 and 1 texels.
    return Build(Header(DxgiFormat::Bc1UnormSrgb, 8, 8, 4), (4 + 1 + 1 + 1) * 8);
}
