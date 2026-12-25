#include <RealityEditor/Project/RenderSettingGroups.h>

#include <iterator>

namespace reality::editor
{
namespace
{

constexpr RenderChoice kShadowFilters[] = {{0, "Hard"}, {1, "PCF"}, {2, "Contact Hardening (PCSS)"}};
constexpr RenderChoice kCascadeSizes[] = {{1024, "1024"}, {2048, "2048"}, {4096, "4096"}, {8192, "8192"}};
constexpr RenderChoice kAtlasSizes[] = {{2048, "2048"}, {4096, "4096"}, {8192, "8192"}};
constexpr RenderChoice kMapSizes[] = {{128, "128"}, {256, "256"}, {512, "512"}, {1024, "1024"}, {2048, "2048"}};
constexpr RenderChoice kSkySizes[] = {{64, "64"}, {128, "128"}, {256, "256"}, {512, "512"}, {1024, "1024"}};
constexpr RenderChoice kTonemappers[] = {{0, "Linear"}, {1, "Khronos PBR Neutral"}};
constexpr RenderChoice kAnisotropies[] = {{1, "Off"}, {2, "2x"}, {4, "4x"}, {8, "8x"}, {16, "16x"}};

constexpr RenderSetting kSunShadows[] = {
    {"r.Shadows.Enabled", "Shadows"},
    {"r.Shadows.Filter", "Filter", RenderNeed::None, kShadowFilters},
    {"r.Shadows.CSM.Count", "Cascades"},
    {"r.Shadows.CSM.Resolution", "Cascade Resolution", RenderNeed::None, kCascadeSizes},
    {"r.Shadows.CSM.Distance", "Shadow Distance"},
    {"r.Shadows.PCF.Radius", "PCF Radius"},
    {"r.Shadows.PCF.Samples", "PCF Samples"},
    {"r.Shadows.PCSS.SearchSamples", "PCSS Search"},
    {"r.Shadows.PCSS.FilterSamples", "PCSS Filter"},
    {"r.Shadows.PCSS.SamplesPerTexel", "PCSS per Texel"},
    {"r.Shadows.PCSS.MinRadius", "PCSS Min Radius"},
    {"r.Shadows.PCSS.MaxRadius", "PCSS Max Radius"},
    {"r.Shadows.PCSS.FarLayer", "PCSS Far Layer"},
};
constexpr RenderSetting kSunShadowsAdvanced[] = {
    {"r.Shadows.CSM.FirstDistance", "First Cascade"},
    {"r.Shadows.CSM.CasterDistance", "Caster Distance"},
    {"r.Shadows.CSM.Transition", "Cascade Transition"},
    {"r.Shadows.CSM.MaxErrorTexels", "Mesh Error"},
    {"r.Shadows.Cache.Enabled", "Cache"},
    {"r.Shadows.Cache.Guard", "Cache Guard"},
    {"r.Shadows.Cache.RefreshFraction", "Cache Refresh"},
    {"r.Shadows.Cache.UpdatesPerFrame", "Cache Updates"},
    {"r.Shadows.Bias.Depth", "Depth Bias"},
    {"r.Shadows.Bias.Slope", "Slope Bias"},
    {"r.Shadows.Bias.Normal", "Normal Bias"},
    {"r.Shadows.Bias.MaxSlope", "Max Slope"},
    {"r.Shadows.Bias.GrazingCosine", "Grazing Cosine"},
};

constexpr RenderSetting kLocalShadows[] = {
    {"r.Shadows.Local.Enabled", "Local Shadows"},
    {"r.Shadows.Local.MaxLights", "Max Lights"},
    {"r.Shadows.Local.AtlasSize", "Atlas Size", RenderNeed::None, kAtlasSizes},
    {"r.Shadows.Local.AtlasPages", "Atlas Pages"},
    {"r.Shadows.Local.MaxResolution", "Max Resolution", RenderNeed::None, kMapSizes},
    {"r.Shadows.Local.ResolutionScale", "Resolution Scale"},
    {"r.Shadows.Local.MaxDistance", "Shadow Distance"},
    {"r.Shadows.Local.MinPixels", "Min Light Size"},
    {"r.Shadows.Local.FilterSamples", "Filter Samples"},
    {"r.Shadows.Local.SearchSamples", "Search Samples"},
};
constexpr RenderSetting kLocalShadowsAdvanced[] = {
    {"r.Shadows.Local.Hysteresis", "Hysteresis"},
    {"r.Shadows.Local.BlendFrames", "Resolution Blend"},
    {"r.Shadows.Local.FacesPerFrame", "Faces per Frame"},
    {"r.Shadows.Local.AheadFacesPerFrame", "Faces Ahead"},
    {"r.Shadows.Local.FaceBlend", "Face Blend"},
    {"r.Shadows.Local.NearPlane", "Near Plane"},
    {"r.Shadows.Local.MaxErrorTexels", "Mesh Error"},
    {"r.Shadows.Local.MinContribution", "Min Contribution"},
};

constexpr RenderSetting kRayTracing[] = {
    {"r.RayTracing.Enabled", "Ray Tracing", RenderNeed::RayTracing},
    {"r.Shadows.RayTraced", "Ray Traced Sun", RenderNeed::RayTracingEnabled},
};
constexpr RenderSetting kRayTracingAdvanced[] = {
    {"r.Shadows.RayTraced.MaxHistory", "History Frames", RenderNeed::RayTracingEnabled},
    {"r.Shadows.RayTraced.MaxFilterRadius", "Filter Radius", RenderNeed::RayTracingEnabled},
    {"r.Shadows.RayTraced.HistoryClamp", "History Clamp", RenderNeed::RayTracingEnabled},
};

constexpr RenderSetting kLights[] = {
    {"r.ForwardPlus.Lights", "Point/Spot Lights"},
    {"r.ForwardPlus.Translucents", "Translucency"},
    {"r.Lights.MaxDistance", "Light Distance"},
    {"r.Lights.DistanceFade", "Distance Fade"},
};
constexpr RenderSetting kLightsAdvanced[] = {
    {"r.ForwardPlus.TileSize", "Grid Tile Size"},
    {"r.ForwardPlus.Slices", "Grid Slices"},
    {"r.ForwardPlus.MaxDistance", "Grid Distance"},
};

constexpr RenderSetting kEnvironment[] = {
    {"r.Environment.SpecularSize", "Sky Resolution", RenderNeed::None, kSkySizes},
    {"r.Environment.SampleCount", "Sky Samples"},
};

constexpr RenderSetting kGeometry[] = {
    {"r.Mesh.MaxErrorPixels", "LOD Screen Error"},
    {"r.Meshlets.Enabled", "Meshlets"},
    {"r.Meshlets.MeshShaders", "Mesh Shaders", RenderNeed::MeshShaders},
    {"r.Meshlets.ConeCulling", "Cone Culling"},
    {"r.Culling.Frustum", "Frustum Culling"},
    {"r.Culling.Occlusion", "Occlusion Culling"},
};
constexpr RenderSetting kGeometryAdvanced[] = {
    {"r.Meshlets.MaxNodes", "Max Tree Nodes"},
    {"r.Meshlets.MaxCandidates", "Max Candidates"},
    {"r.Meshlets.MaxVisible", "Max Visible"},
    {"r.Meshlets.MaxTriangles", "Max Triangles"},
};

constexpr RenderSetting kTextures[] = {
    {"r.Textures.MaxAnisotropy", "Anisotropy", RenderNeed::Anisotropy, kAnisotropies},
};

constexpr RenderSetting kImage[] = {
    {"r.Tonemap.Mode", "Tonemapper", RenderNeed::None, kTonemappers},
    {"r.Tonemap.Dither", "Dithering"},
};

constexpr RenderSetting kLoading[] = {
    {"r.Loading.UploadBudgetMB", "Upload per Frame"},
    {"r.RenderAssets.RetainedFrames", "Keep Unused"},
};

constexpr RenderSettingGroup kGroups[] = {
    {"Sun Shadows", kSunShadows, kSunShadowsAdvanced},
    {"Local Shadows", kLocalShadows, kLocalShadowsAdvanced},
    {"Ray Tracing", kRayTracing, kRayTracingAdvanced},
    {"Lights", kLights, kLightsAdvanced},
    {"Environment", kEnvironment},
    {"Geometry", kGeometry, kGeometryAdvanced},
    {"Textures", kTextures},
    {"Image", kImage},
    {"Loading", kLoading},
};

constexpr std::string_view kInternal[] = {
    "r.BindingSets.",
    "r.Bindless.",
    "r.Culling.OnCpu",
    "r.Debug.",
    "r.DebugDraw.",
    "r.Device.",
    "r.FramesInFlight",
    "r.Mesh.Lod",
    "r.OffscreenView.",
    "r.Outline.",
    "r.PipelineCache.", // "Shader Compilation".
    "r.Pipelines.",     // "Shader Compilation".
    "r.RayTracing.BlasCompaction",
    "r.RDG.",
    "r.RenderThread.",
    "r.Shaders.",
    "r.StartupScreen.",
    "r.Swapchain.", // "Application".
    "r.TemporalJitter.",
    "r.Upload.",
};

} // namespace

std::span<const RenderSettingGroup> RenderSettingGroups::GetAll() noexcept
{
    return {kGroups, std::size(kGroups)};
}

std::span<const std::string_view> RenderSettingGroups::GetInternal() noexcept
{
    return {kInternal, std::size(kInternal)};
}

} // namespace reality::editor
