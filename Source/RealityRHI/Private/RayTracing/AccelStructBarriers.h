#pragma once

namespace nvrhi
{
class ICommandList;
}

namespace reality::rhi
{

// The global memory barriers of acceleration structures that NVRHI does not record. Its barriers only cover the buffer
// of the resource that changes state, so they never reach the bottom level structures that a top level one refers to
// by address; and they give build inputs the access ACCELERATION_STRUCTURE_READ, while Vulkan reads them with
// SHADER_READ.
// Source: Vulkan specification, "Acceleration Structures" and vkCmdBuildAccelerationStructuresKHR.
//
// All of them need an open list, and end its render pass.
class AccelStructBarriers
{
public:
    // Before the builds and compacting copies of bottom level structures: whatever was written before, such as the
    // vertices, the indices and the structures that are copied.
    static void BeforeBottomLevelBuilds(nvrhi::ICommandList& commandList);

    // Before refits: they wait for what traces against the structures and for what writes the vertices, but not for
    // other builds.
    static void BeforeRefit(nvrhi::ICommandList& commandList);

    // Between the builds and the queries of their compacted sizes.
    static void BeforeCompactedSizeQueries(nvrhi::ICommandList& commandList);

    // Before the build of a top level structure: it waits for the builds, refits and copies, and makes the bottom level
    // structures visible also to the shaders that trace.
    static void BeforeTopLevelBuild(nvrhi::ICommandList& commandList);
};

} // namespace reality::rhi
