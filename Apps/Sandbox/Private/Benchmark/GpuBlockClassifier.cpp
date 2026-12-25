#include "GpuBlockClassifier.h"

#include <algorithm>
#include <iterator>

namespace reality::sandbox
{

namespace
{

struct NamedPass
{
    std::string_view name; // Or the start of it, up to a point.
    GpuBlock block;
};

constexpr NamedPass kPasses[] = {
    {"DepthPrepass", GpuBlock::Geometry},
    {"HZB", GpuBlock::Geometry},
    {"CullingCounters", GpuBlock::Geometry},
    {"GBuffer", GpuBlock::Geometry},
    {"ShadowCopy", GpuBlock::SunShadows},
    {"UploadShadows", GpuBlock::SunShadows},
    {"ShadowMask", GpuBlock::SunShadows},
    {"RayShadow", GpuBlock::SunShadows}, // In place of ShadowMask.
    {"LocalShadowCopy", GpuBlock::LocalShadows},
    {"LightGrid", GpuBlock::Lighting},
    {"DfgLut", GpuBlock::Lighting},
    {"Environment", GpuBlock::Lighting},
    {"Lighting", GpuBlock::Lighting},
    {"Sky", GpuBlock::SkyAndTranslucents},
    {"Translucents", GpuBlock::SkyAndTranslucents},
    {"Tonemap", GpuBlock::PostProcess},
    {"BuildTlas", GpuBlock::Other}, // The budgets are without ray tracing.
    {"OutlineSeeds", GpuBlock::Other},
    {"OutlineJumpFlood", GpuBlock::Other},
    {"OutlineComposite", GpuBlock::Other},
    {"DebugDraw", GpuBlock::Other},
    {"UI", GpuBlock::Other},
    {"ImGui", GpuBlock::Other},
    {"Capture", GpuBlock::Other},
    {"Composite", GpuBlock::Other},
};

// Those of more than one block.
constexpr std::string_view kSharedPasses[] = {
    "UploadFrame",      "UploadPersistentBuffer", "UploadDynamicBuffer", "InstanceCulling", "ClusterCulling",
    "ClusterTraversal", "ShadowDepth",            "ShadowCeiling",
};

std::string_view GetFamily(std::string_view pass) noexcept
{
    return pass.substr(0, pass.find('.'));
}

const NamedPass* Find(std::string_view family) noexcept
{
    const NamedPass* const found = std::ranges::find(kPasses, family, &NamedPass::name);
    return found != std::end(kPasses) ? found : nullptr;
}

} // namespace

GpuBlock GpuBlockClassifier::Classify(std::string_view pass) noexcept
{
    const std::string_view family = GetFamily(pass);
    if (const NamedPass* const named = Find(family))
    {
        // What comes after the last pass of a section is of the next one.
        if (family == "GBuffer")
        {
            m_section = GpuBlock::SunShadows;
        }
        else if (family == "ShadowMask" || family == "RayShadow")
        {
            m_section = GpuBlock::LocalShadows;
        }
        else if (family == "Lighting" || family == "Sky" || family == "Tonemap")
        {
            m_section = GpuBlock::SkyAndTranslucents;
        }
        return named->block;
    }
    return std::ranges::find(kSharedPasses, family) != std::end(kSharedPasses) ? m_section : GpuBlock::Other;
}

bool GpuBlockClassifier::IsKnown(std::string_view pass) noexcept
{
    const std::string_view family = GetFamily(pass);
    return Find(family) != nullptr || std::ranges::find(kSharedPasses, family) != std::end(kSharedPasses);
}

} // namespace reality::sandbox
