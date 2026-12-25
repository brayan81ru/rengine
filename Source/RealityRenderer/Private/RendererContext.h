#pragma once

namespace reality::rendercore
{
class BindingSetCache;
class PipelineLibrary;
}

namespace reality::rhi
{
class BindlessTables;
class Device;
class SamplerCache;
}

namespace reality::renderer
{

class BindingLayoutCache;

// What the parts of a SceneRenderer need to create and draw things. All of it outlives them.
struct RendererContext
{
    rhi::Device& device;
    rendercore::PipelineLibrary& pipelines;
    rhi::BindlessTables& tables;
    rhi::SamplerCache& samplers;
    rendercore::BindingSetCache& bindingSets; // Of SharedRenderResources.

    // rhi::RayTracingSupport::IsEnabled when it was created. MeshTables then creates what a BLAS reads, the indices and the
    // vertices of LOD 0, with isAccelStructBuildInput; and there is a RayTracingScene.
    bool isRayTracing = false;

    BindingLayoutCache* layouts = nullptr; // nullptr: every pass has its own ones. See BindingLayoutCache::GetOrCreate.
};

} // namespace reality::renderer
