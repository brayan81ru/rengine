#include "Meshlets/MeshletSettings.h"

#include "ShaderTypes/WorkQueueHeader.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/MeshClusterFormat.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceFeature.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

static_assert(MeshletSettings::kMaxVisible <= WorkQueueHeader::kMaxCapacity);
// The index of a vertex: the largest one that Vulkan guarantees without fullDrawIndexUint32 has 24 bits.
static_assert(std::uint64_t{MeshletSettings::kMaxVisible} * core::MeshClusterFormat::kMaxVertices <= 1u << 24);

// A list needs room for something, or a frame would never draw anything.
constexpr std::uint32_t kMinCapacity = 64;
// Three indices of 32 bits for each one, in the 128 MiB that Vulkan guarantees for a storage buffer.
constexpr std::uint32_t kMaxTriangles = (1u << 27) / 12;

core::CVar<bool> CVarEnabled("r.Meshlets.Enabled", true,
                             "Draws the meshes that have clusters with them, each part with the detail that it needs, "
                             "and not with their levels of detail.");
core::CVar<bool> CVarMeshShaders("r.Meshlets.MeshShaders", true,
                                 "Draws the clusters with mesh shaders if the device has them. The image is the same.");
core::CVar<bool> CVarConeCulling("r.Meshlets.ConeCulling", true,
                                 "Does not draw the clusters whose triangles are all seen from behind.");
core::CVar<std::int32_t> CVarMaxNodes("r.Meshlets.MaxNodes", 131072,
                                      "Nodes of the hierarchies of clusters in each step of their traversal. Those that "
                                      "do not fit are not drawn.", core::CVarFlags::None, {.m_min = 64});
core::CVar<std::int32_t> CVarMaxCandidates("r.Meshlets.MaxCandidates", 524288,
                                           "Clusters to test in each pass of the culling. Those that do not fit are not "
                                           "drawn.", core::CVarFlags::None, {.m_min = 64});
core::CVar<std::int32_t> CVarMaxVisible("r.Meshlets.MaxVisible", 131072,
                                        "Clusters to draw in each pass of the culling, at most 262144. Those that do "
                                        "not fit are not drawn.",
                                        core::CVarFlags::None, {.m_min = 64, .m_max = 262144});
core::CVar<std::int32_t> CVarMaxTriangles("r.Meshlets.MaxTriangles", 4194304,
                                          "Triangles of clusters to draw in each pass of the culling without mesh "
                                          "shaders, 12 bytes each one. Those that do not fit are not drawn.",
                                          core::CVarFlags::None, {.m_min = 64, .m_max = 11184810});

std::uint32_t GetCapacity(const core::CVar<std::int32_t>& variable, std::uint32_t max)
{
    return std::clamp(static_cast<std::uint32_t>(std::max(variable.Get(), 0)), kMinCapacity, max);
}

} // namespace

MeshletSettings MeshletSettings::FromCVars(const rhi::DeviceCaps& caps)
{
    MeshletSettings settings;
    settings.isEnabled = CVarEnabled.Get();
    settings.backend = CVarMeshShaders.Get() && caps.Has(rhi::DeviceFeature::MeshShader) ? ClusterBackend::MeshShader
                                                                                         : ClusterBackend::IndexBuffer;
    settings.isConeCulling = CVarConeCulling.Get();
    settings.maxNodes = GetCapacity(CVarMaxNodes, WorkQueueHeader::kMaxCapacity);
    settings.maxCandidates = GetCapacity(CVarMaxCandidates, WorkQueueHeader::kMaxCapacity);
    settings.maxVisible = GetCapacity(CVarMaxVisible, kMaxVisible);
    settings.maxTriangles = GetCapacity(CVarMaxTriangles, kMaxTriangles);
    return settings;
}

} // namespace reality::renderer
