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

// What the parts of a SceneRenderer need to create and draw things. All of it outlives them.
struct RendererContext
{
    rhi::Device& device;
    rendercore::PipelineLibrary& pipelines;
    rhi::BindlessTables& tables;
    rhi::SamplerCache& samplers;
    rendercore::BindingSetCache& bindingSets; // Of the SceneRenderer.
};

} // namespace reality::renderer
