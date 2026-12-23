#pragma once

#include <RealityRenderCore/RDG/RdgBufferId.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RendererContext;

// A structured buffer that the CPU writes again in every frame, such as the lines of the debug draw. It is written in
// the queue of the GPU, in order with its previous uses, so one copy is enough. It doubles its size when it is full,
// and never shrinks.
//
// Ownership: the pass that uses it. Threads: the Render Thread.
class DynamicBuffer
{
public:
    // stride: of the elements. capacity: elements at the start, not zero. nullptr, with the reason logged, if it could
    // not be created. isIndirectArguments: whether draws and dispatches may take their arguments from it.
    static std::unique_ptr<DynamicBuffer> Create(const RendererContext& context, std::string name,
                                                 std::uint32_t stride, std::uint32_t capacity,
                                                 bool isIndirectArguments = false);

    DynamicBuffer(const DynamicBuffer&) = delete;
    DynamicBuffer& operator=(const DynamicBuffer&) = delete;

    // Declares the pass that writes it. Whoever reads it declares the id that is returned. At most once for each graph.
    // data: whole elements, that live until the graph has been executed. Invalid, and nothing is declared, if it is
    // empty, or if the buffer could not grow, which is logged.
    rendercore::RdgBufferId AddUploadPass(rendercore::RenderGraph& graph, std::span<const std::byte> data);

    // The buffer as it is, for a shader that has to bind it although it reads nothing. Not in a graph with AddUploadPass.
    rendercore::RdgBufferId Import(rendercore::RenderGraph& graph) const;

    // In the ShaderResource state outside of the graph. It changes when it grows: ask for it after AddUploadPass.
    nvrhi::IBuffer* Get() const noexcept { return m_buffer.Get(); }

private:
    DynamicBuffer(const RendererContext& context, std::string name, std::uint32_t stride,
                  bool isIndirectArguments) noexcept;

    bool Grow(std::uint32_t capacity);

    const RendererContext& m_context;
    std::string m_name;
    std::uint32_t m_stride;
    bool m_isIndirectArguments;
    std::uint32_t m_capacity = 0;
    nvrhi::BufferHandle m_buffer;
};

} // namespace reality::renderer
