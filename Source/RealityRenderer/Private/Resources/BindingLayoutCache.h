#pragma once

#include <nvrhi/nvrhi.h>

#include <vector>

namespace reality::rhi
{
class Device;
}

namespace reality::renderer
{

struct RendererContext;

// One layout object for all the equal descriptions. PipelineLibrary tells pipelines apart by the layout objects, so the
// passes of every view of a scene, which create their own layouts, have the same pipelines and none is compiled twice.
//
// Ownership: SharedRenderResources. The Device must outlive it. Threads: the Render Thread.
class BindingLayoutCache
{
public:
    explicit BindingLayoutCache(rhi::Device& device) noexcept;

    BindingLayoutCache(const BindingLayoutCache&) = delete;
    BindingLayoutCache& operator=(const BindingLayoutCache&) = delete;

    // As GpuFactory::CreateLayout, whose offsets it has: those of desc are ignored.
    nvrhi::BindingLayoutHandle Get(const nvrhi::BindingLayoutDesc& desc);

    // Of RendererContext::layouts, or a new one without it.
    static nvrhi::BindingLayoutHandle GetOrCreate(const RendererContext& context, const nvrhi::BindingLayoutDesc& desc);

private:
    struct Entry
    {
        nvrhi::BindingLayoutDesc desc{};
        nvrhi::BindingLayoutHandle layout{};
    };

    rhi::Device& m_device;
    std::vector<Entry> m_entries; // A few tens, and only looked at when a pass is created.
};

} // namespace reality::renderer
