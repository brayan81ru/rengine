// Includes every format header, so their layout asserts run on every platform.
#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Formats/DdsFileHeader.h>
#include <RealityCore/Formats/DdsHeader.h>
#include <RealityCore/Formats/DdsHeaderDxt10.h>
#include <RealityCore/Formats/DdsPixelFormat.h>
#include <RealityCore/Formats/DxgiFormat.h>
#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/ManifestEntry.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/ManifestSection.h>
#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialBlendMode.h>
#include <RealityCore/Formats/MaterialFilter.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialParameterType.h>
#include <RealityCore/Formats/MaterialSection.h>
#include <RealityCore/Formats/MaterialTexture.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshLod.h>
#include <RealityCore/Formats/MeshMaterialSlot.h>
#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshSubmesh.h>
#include <RealityCore/Formats/MeshVertexAttributes.h>
#include <RealityCore/Formats/MeshVertexColor.h>
#include <RealityCore/Formats/MeshVertexPosition.h>
#include <RealityCore/Formats/MeshVertexTexCoord.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <string_view>

using namespace reality::core;

namespace
{

// The magics are stored little-endian, so their bytes in the file spell the name.
bool Spells(std::uint32_t magic, std::string_view text)
{
    char bytes[sizeof(magic)];
    std::memcpy(bytes, &magic, sizeof(magic));
    return text == std::string_view(bytes, sizeof(bytes));
}

} // namespace

TEST_CASE("The magics of the asset formats spell their names")
{
    CHECK(Spells(MeshFormat::kMagic, "RMSH"));
    CHECK(Spells(MaterialFormat::kMagic, "RMAT"));
    CHECK(Spells(ManifestFormat::kMagic, "RMAN"));
    CHECK(Spells(DdsFileHeader::kMagic, "DDS "));
}

TEST_CASE("The id of an asset is the FNV-1a of its logical path")
{
    // Fixed values: changing them breaks every cooked file.
    CHECK(AssetId::FromPath("").m_value == 0xCBF29CE484222325ull);
    CHECK(AssetId::FromPath("a").m_value == 0xAF63DC4C8601EC8Cull);
    CHECK(AssetId::FromPath("Characters/Hero.rmesh") != AssetId::FromPath("Characters/hero.rmesh"));
}
