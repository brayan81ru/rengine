#include <Cook/CookSettingsCVars.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/DdsFileHeader.h>
#include <RealityCore/Formats/MeshFormat.h>

#include <algorithm>
#include <cstdint>

namespace reality::cooker
{

namespace
{

const CookSettings kDefaults;

core::CVar<std::int32_t> CVarMaxSourceFileMb("sys.Cooker.MaxSourceFileMB",
    static_cast<std::int32_t>(kDefaults.maxSourceBytes / (1024 * 1024)),
    "Largest source file that the cooker reads, in MiB.");
core::CVar<std::int32_t> CVarMaxTriangles("sys.Cooker.Mesh.MaxTriangles",
    static_cast<std::int32_t>(kDefaults.maxTriangles), "Largest number of triangles of a mesh.");
core::CVar<std::int32_t> CVarLodCount("sys.Cooker.Mesh.LodCount",
    static_cast<std::int32_t>(kDefaults.lodCount), "Levels of detail to generate, LOD 0 included (1 to 8).");
core::CVar<float> CVarLodRatio("sys.Cooker.Mesh.LodTriangleRatio", kDefaults.lodTriangleRatio,
    "Target triangles of each LOD relative to the previous one.");
core::CVar<float> CVarLodError("sys.Cooker.Mesh.LodMaxRelativeError", kDefaults.lodMaxRelativeError,
    "Largest simplification error, relative to the largest side of the bounds of the mesh.");
core::CVar<float> CVarOverdraw("sys.Cooker.Mesh.OverdrawThreshold", kDefaults.overdrawThreshold,
    "Vertex cache efficiency that the overdraw optimization may lose (1 = none).");

core::CVar<bool> CVarClusters("sys.Cooker.Mesh.Clusters.Enabled", kDefaults.clusters.isEnabled,
    "Write the hierarchy of clusters (meshlets) of the meshes.");
core::CVar<std::int32_t> CVarClusterMinTriangles("sys.Cooker.Mesh.Clusters.MinTriangles",
    static_cast<std::int32_t>(kDefaults.clusters.minTriangles),
    "Meshes with fewer triangles have no hierarchy of clusters.");
core::CVar<std::int32_t> CVarClusterGroupSize("sys.Cooker.Mesh.Clusters.GroupSize",
    static_cast<std::int32_t>(kDefaults.clusters.groupSize),
    "Clusters that are simplified together, on average (4 to 24).");
core::CVar<float> CVarClusterSimplifyRatio("sys.Cooker.Mesh.Clusters.SimplifyRatio", kDefaults.clusters.simplifyRatio,
    "Target triangles of each level of clusters relative to the previous one.");
core::CVar<float> CVarClusterStuckRatio("sys.Cooker.Mesh.Clusters.StuckRatio", kDefaults.clusters.stuckRatio,
    "A group that keeps more than this part of its triangles is not simplified again.");
core::CVar<float> CVarClusterConeWeight("sys.Cooker.Mesh.Clusters.ConeWeight", kDefaults.clusters.coneWeight,
    "0 makes clusters as round as possible, 1 with normals as similar as possible.");

core::CVar<std::string> CVarColorFormat("sys.Cooker.Texture.ColorFormat", "auto",
    "Format of color textures: auto (bc7), bc1, bc2, bc3, bc7 or rgba8. Written as sRGB.");
core::CVar<std::string> CVarDataFormat("sys.Cooker.Texture.DataFormat", "auto",
    "Format of linear data textures: auto (bc4 for a single channel, else bc7), bc1 to bc5, bc7 or rgba8.");
core::CVar<std::string> CVarNormalFormat("sys.Cooker.Texture.NormalFormat", "auto",
    "Format of normal maps: auto (bc5), bc5, bc7 or rgba8.");
core::CVar<std::string> CVarHdrFormat("sys.Cooker.Texture.HdrFormat", "auto",
    "Format of floating point textures: auto (bc6h), bc6h or rgba16f.");
core::CVar<bool> CVarGenerateMips("sys.Cooker.Texture.GenerateMips", kDefaults.texture.generateMips,
    "Write the whole mip chain.");
core::CVar<bool> CVarAlphaWeightedMips("sys.Cooker.Texture.AlphaWeightedMips", kDefaults.texture.alphaWeightedMips,
    "Weigh the color of each texel by its alpha when filtering mips of transparent color textures.");
core::CVar<std::int32_t> CVarMaxDimension("sys.Cooker.Texture.MaxDimension",
    static_cast<std::int32_t>(kDefaults.texture.maxDimension), "Larger textures are filtered down (1 to 16384).");
core::CVar<std::int32_t> CVarMaxPixels("sys.Cooker.Texture.MaxMegapixels",
    static_cast<std::int32_t>(kDefaults.texture.maxPixels / (1024 * 1024)),
    "Largest source image, in units of 1024 x 1024 pixels.");
core::CVar<std::int32_t> CVarRefinePasses("sys.Cooker.Texture.RefinePasses",
    static_cast<std::int32_t>(kDefaults.texture.refinePasses),
    "Least squares passes of the block compressors (0 to 16). More is slower and a bit better.");
core::CVar<std::int32_t> CVarWorkers("sys.Cooker.Texture.Workers", 0,
    "Threads that compress textures and generate fonts; 0 picks by the machine. They do not change the output.");

core::CVar<std::int32_t> CVarShaderTimeout("sys.Cooker.Shader.Timeout",
    static_cast<std::int32_t>(kDefaults.shaderTimeout.count()), "Milliseconds for each run of dxc or spirv-val.");

core::CVar<float> CVarFontEmSize("sys.Cooker.Font.EmSize", kDefaults.font.emSize,
    "Texels of the atlas for one em (16 to 256).");
core::CVar<float> CVarFontRange("sys.Cooker.Font.DistanceRange", kDefaults.font.distanceRange,
    "Texels between the values 0 and 1 of the distance field (2 to 32).");
core::CVar<std::int32_t> CVarFontAtlas("sys.Cooker.Font.MaxAtlasDimension",
    static_cast<std::int32_t>(kDefaults.font.maxAtlasDimension), "Largest side of a font atlas (64 to 16384).");
core::CVar<std::string> CVarFontCharacters("sys.Cooker.Font.Characters", kDefaults.font.characters,
    "Code points of the fonts, in hexadecimal and as ranges, such as 20-7E,A0-FF,2026.");

} // namespace

CookSettings CookSettingsCVars::Read()
{
    CookSettings settings;
    settings.shaderTimeout = std::chrono::milliseconds(std::max<std::int32_t>(CVarShaderTimeout.Get(), 1));
    settings.maxSourceBytes = static_cast<std::uint64_t>(std::max<std::int32_t>(CVarMaxSourceFileMb.Get(), 1)) * 1024 * 1024;
    // The upper bound keeps three indices per triangle within 32 bits.
    settings.maxTriangles = static_cast<std::uint32_t>(std::clamp<std::int32_t>(CVarMaxTriangles.Get(), 1, 100'000'000));
    settings.lodCount = static_cast<std::uint32_t>(std::clamp<std::int32_t>(
        CVarLodCount.Get(), 1, static_cast<std::int32_t>(core::MeshFormat::kMaxLodCount)));
    // Written so that a NaN given by the user ends in the range too.
    const auto clamped = [](float value, float low, float high, float fallback) {
        return value >= low && value <= high ? value : fallback;
    };
    settings.lodTriangleRatio = clamped(CVarLodRatio.Get(), 0.01f, 0.99f, kDefaults.lodTriangleRatio);
    settings.lodMaxRelativeError = clamped(CVarLodError.Get(), 0.0f, 1.0f, kDefaults.lodMaxRelativeError);
    settings.overdrawThreshold = clamped(CVarOverdraw.Get(), 1.0f, 3.0f, kDefaults.overdrawThreshold);
    ClusterSettings& clusters = settings.clusters;
    clusters.isEnabled = CVarClusters.Get();
    clusters.minTriangles = static_cast<std::uint32_t>(std::max<std::int32_t>(CVarClusterMinTriangles.Get(), 0));
    clusters.groupSize = static_cast<std::uint32_t>(std::clamp<std::int32_t>(CVarClusterGroupSize.Get(), 4, 24));
    clusters.simplifyRatio = clamped(CVarClusterSimplifyRatio.Get(), 0.01f, 0.99f, kDefaults.clusters.simplifyRatio);
    clusters.stuckRatio = clamped(CVarClusterStuckRatio.Get(), 0.01f, 0.99f, kDefaults.clusters.stuckRatio);
    clusters.coneWeight = clamped(CVarClusterConeWeight.Get(), 0.0f, 1.0f, kDefaults.clusters.coneWeight);
    TextureSettings& texture = settings.texture;
    texture.colorFormat = CVarColorFormat.Get();
    texture.dataFormat = CVarDataFormat.Get();
    texture.normalFormat = CVarNormalFormat.Get();
    texture.hdrFormat = CVarHdrFormat.Get();
    texture.generateMips = CVarGenerateMips.Get();
    texture.alphaWeightedMips = CVarAlphaWeightedMips.Get();
    texture.maxDimension = static_cast<std::uint32_t>(std::clamp<std::int32_t>(
        CVarMaxDimension.Get(), 1, static_cast<std::int32_t>(core::DdsFileHeader::kMaxDimension2D)));
    texture.maxPixels =
        static_cast<std::uint64_t>(std::clamp<std::int32_t>(CVarMaxPixels.Get(), 1, 1024)) * 1024 * 1024;
    texture.refinePasses = static_cast<std::uint32_t>(std::clamp<std::int32_t>(CVarRefinePasses.Get(), 0, 16));
    texture.workerCount = static_cast<std::uint32_t>(std::clamp<std::int32_t>(CVarWorkers.Get(), 0, 256));
    FontSettings& font = settings.font;
    font.emSize = clamped(CVarFontEmSize.Get(), 16.0f, 256.0f, kDefaults.font.emSize);
    font.distanceRange = clamped(CVarFontRange.Get(), 2.0f, 32.0f, kDefaults.font.distanceRange);
    font.maxAtlasDimension = static_cast<std::uint32_t>(std::clamp<std::int32_t>(
        CVarFontAtlas.Get(), 64, static_cast<std::int32_t>(core::DdsFileHeader::kMaxDimension2D)));
    font.characters = CVarFontCharacters.Get();
    return settings;
}

} // namespace reality::cooker
