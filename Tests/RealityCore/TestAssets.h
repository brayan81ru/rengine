#pragma once

#include "AssetImage.h"

#include <RealityCore/Formats/DdsFileHeader.h>
#include <RealityCore/Formats/ManifestEntry.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialOption.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialTexture.h>
#include <RealityCore/Formats/MeshLod.h>
#include <RealityCore/Formats/MeshMaterialSlot.h>
#include <RealityCore/Formats/MeshSubmesh.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Valid assets of each format, as their parts so that a test can change one and build the file.
struct TestMesh
{
    std::vector<reality::core::MeshMaterialSlot> slots;
    std::vector<reality::core::MeshLod> lods;
    std::vector<reality::core::MeshSubmesh> submeshes;
    std::string strings;

    // Two LODs: a quad with two submeshes, TexCoords1 and Colors, and a triangle.
    TestMesh();
    // With all the streams; the vertices are zero and the indices are those of the LODs.
    AssetImage MakeImage() const;
    std::vector<std::byte> Build() const;
    static std::vector<std::byte> Build(const AssetImage& image);
};

struct TestMaterial
{
    reality::core::MaterialInfo info;
    std::vector<reality::core::MaterialParameter> parameters;
    std::vector<reality::core::MaterialTexture> textures;
    std::vector<reality::core::MaterialOption> options; // None by default.
    reality::core::AssetId parent; // Zero, a master, by default.
    std::string strings;

    TestMaterial();
    AssetImage MakeImage() const;
    std::vector<std::byte> Build() const;
    static std::vector<std::byte> Build(const AssetImage& image);
};

struct TestManifest
{
    struct Asset
    {
        std::string path;
        reality::core::AssetType type = reality::core::AssetType::Unknown;
        std::vector<std::byte> bytes;
        std::vector<std::string> dependencies; // Paths.
    };

    std::vector<reality::core::ManifestEntry> entries;
    std::vector<reality::core::AssetId> dependencies;
    std::string strings;

    // Entries sorted by id, with the hashes and sizes of the bytes.
    explicit TestManifest(const std::vector<Asset>& assets);
    AssetImage MakeImage() const;
    std::vector<std::byte> Build() const;
    static std::vector<std::byte> Build(const AssetImage& image);

    // A mesh that uses a material that uses a texture.
    static std::vector<Asset> SampleAssets();
};

class TestTexture
{
public:
    // A .dds of zeros but for its header: the texels have value (offset % 251). texelBytes is what the header asks.
    static std::vector<std::byte> Build(const reality::core::DdsFileHeader& header, std::size_t texelBytes);
    static reality::core::DdsFileHeader Header(reality::core::DxgiFormat format, std::uint32_t width,
                                               std::uint32_t height, std::uint32_t mipCount = 1);
    // 8 x 8 BC1 with all its mips.
    static std::vector<std::byte> Sample();
};
