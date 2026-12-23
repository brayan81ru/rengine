#include "Meshlets/MeshletSettings.h"
#include "ShaderTypes/WorkQueueHeader.h"

#include "../RealityRHI/Gpu/ScopedCVar.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceFeature.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <limits>

using namespace reality;
using namespace reality::renderer;

TEST_CASE("MeshletSettings: mesh shaders only if the device has them and the CVar allows them")
{
    rhi::DeviceCaps caps;
    CHECK(MeshletSettings::FromCVars(caps).backend == ClusterBackend::IndexBuffer);
    caps.features.Add(rhi::DeviceFeature::MeshShader);
    CHECK(MeshletSettings::FromCVars(caps).backend == ClusterBackend::MeshShader);
    const ScopedCVar disabled("r.Meshlets.MeshShaders", false);
    CHECK(MeshletSettings::FromCVars(caps).backend == ClusterBackend::IndexBuffer);
}

TEST_CASE("MeshletSettings: the defaults of the CVars are those of the struct, and the limits are kept")
{
    const rhi::DeviceCaps caps;
    const MeshletSettings defaults;
    MeshletSettings settings = MeshletSettings::FromCVars(caps);
    CHECK(settings.isEnabled == defaults.isEnabled);
    CHECK(settings.isConeCulling == defaults.isConeCulling);
    CHECK(settings.maxNodes == defaults.maxNodes);
    CHECK(settings.maxCandidates == defaults.maxCandidates);
    CHECK(settings.maxVisible == defaults.maxVisible);
    CHECK(settings.maxTriangles == defaults.maxTriangles);

    for (const std::int32_t value : {std::numeric_limits<std::int32_t>::min(), -1, 0, 1000,
                                     std::numeric_limits<std::int32_t>::max()})
    {
        CAPTURE(value);
        const ScopedCVar nodes("r.Meshlets.MaxNodes", value);
        const ScopedCVar candidates("r.Meshlets.MaxCandidates", value);
        const ScopedCVar visible("r.Meshlets.MaxVisible", value);
        const ScopedCVar triangles("r.Meshlets.MaxTriangles", value);
        settings = MeshletSettings::FromCVars(caps);
        for (const std::uint32_t capacity :
             {settings.maxNodes, settings.maxCandidates, settings.maxVisible, settings.maxTriangles})
        {
            CHECK(capacity >= 64);
            CHECK((value != 1000 || capacity == 1000));
        }
        CHECK(settings.maxNodes <= WorkQueueHeader::kMaxCapacity);
        CHECK(settings.maxCandidates <= WorkQueueHeader::kMaxCapacity);
        CHECK(settings.maxVisible <= MeshletSettings::kMaxVisible);
        CHECK(std::uint64_t{settings.maxTriangles} * 12 <= 1u << 27);
    }
}
