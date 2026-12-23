#include "AssetReport.h"

#include "SandboxLog.h"

#include <RealityCore/Assets/IAssetSource.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Log/Log.h>

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace reality::sandbox
{

namespace
{

std::string_view ToString(core::MaterialBlendMode mode) noexcept
{
    switch (mode)
    {
    case core::MaterialBlendMode::Opaque:
        return "opaque";
    case core::MaterialBlendMode::Masked:
        return "masked";
    case core::MaterialBlendMode::Blend:
        return "blend";
    }
    return "?";
}

// Those that the cooker writes; the number of any other is logged.
std::string_view ToString(core::DxgiFormat format) noexcept
{
    switch (format)
    {
    case core::DxgiFormat::R8G8B8A8Unorm:
        return "RGBA8";
    case core::DxgiFormat::R8G8B8A8UnormSrgb:
        return "RGBA8 sRGB";
    case core::DxgiFormat::R16G16B16A16Float:
        return "RGBA16F";
    case core::DxgiFormat::Bc1Unorm:
        return "BC1";
    case core::DxgiFormat::Bc1UnormSrgb:
        return "BC1 sRGB";
    case core::DxgiFormat::Bc4Unorm:
        return "BC4";
    case core::DxgiFormat::Bc5Unorm:
        return "BC5";
    case core::DxgiFormat::Bc6hUf16:
        return "BC6H";
    case core::DxgiFormat::Bc7Unorm:
        return "BC7";
    case core::DxgiFormat::Bc7UnormSrgb:
        return "BC7 sRGB";
    default:
        return "another format";
    }
}

} // namespace

void AssetReport::Log(const core::AssetInfo& info, const core::MeshView& mesh)
{
    const core::MeshInfo& bounds = mesh.GetInfo();
    REALITY_LOG(LogSandbox, Info,
                "Mesh \"{}\": {} bytes, {} LODs, {} material slots, bounds ({:.3f}, {:.3f}, {:.3f}) to "
                "({:.3f}, {:.3f}, {:.3f}) m",
                info.m_path, info.m_fileSize, mesh.GetLods().size(), mesh.GetMaterialSlots().size(),
                bounds.m_boundsMin[0], bounds.m_boundsMin[1], bounds.m_boundsMin[2], bounds.m_boundsMax[0],
                bounds.m_boundsMax[1], bounds.m_boundsMax[2]);
    for (std::uint32_t lod = 0; lod < mesh.GetLods().size(); ++lod)
    {
        const core::MeshLod data = mesh.GetLods()[lod];
        REALITY_LOG(LogSandbox, Info, "  LOD {}: {} vertices, {} triangles, {} bytes per index, error {:.4f} m", lod,
                    data.m_vertexCount, data.m_indexCount / 3, mesh.GetStreams(lod).m_indexStride, data.m_error);
    }
}

void AssetReport::Log(const core::AssetInfo& info, const core::MaterialView& material,
                      const core::IAssetSource& source)
{
    REALITY_LOG(LogSandbox, Info, "Material \"{}\": shader {}, {}{}", info.m_path, material.GetShader(),
                ToString(material.GetInfo().m_blendMode),
                (material.GetInfo().m_flags & core::MaterialInfo::kFlagTwoSided) != 0 ? ", two sided" : "");
    if (material.IsInstance())
    {
        const auto parent = source.Find(material.GetParent());
        REALITY_LOG(LogSandbox, Info, "  Instance of \"{}\"", parent ? parent->m_path : std::string_view("?"));
    }
    for (const core::MaterialParameter& parameter : material.GetParameters())
    {
        // The value of the type is its number of components, between 1 and 4.
        std::string values;
        for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(parameter.m_type); ++i)
        {
            values += std::format(" {:.3f}", parameter.m_value[i]);
        }
        REALITY_LOG(LogSandbox, Info, "  {} ={}", material.GetString(parameter.m_name), values);
    }
    for (const core::MaterialTexture& texture : material.GetTextures())
    {
        const auto target = source.Find(texture.m_texture);
        REALITY_LOG(LogSandbox, Info, "  {} = \"{}\" (UV {})", material.GetString(texture.m_name),
                    target ? target->m_path : std::string_view("?"), texture.m_texCoordSet);
    }
}

void AssetReport::Log(const core::AssetInfo& info, const core::TextureView& texture)
{
    REALITY_LOG(LogSandbox, Info, "Texture \"{}\": {} bytes, {} x {} {}, {} mips, {} layers", info.m_path,
                info.m_fileSize, texture.GetWidth(), texture.GetHeight(), ToString(texture.GetFormat()),
                texture.GetMipCount(), texture.GetLayerCount());
}

} // namespace reality::sandbox
