#include <Cook/CookSettingsCVars.h>

#include <RealityCore/CVar/CVar.h>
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

} // namespace

CookSettings CookSettingsCVars::Read()
{
    CookSettings settings;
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
    return settings;
}

} // namespace reality::cooker
