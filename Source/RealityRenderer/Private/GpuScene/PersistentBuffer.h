#pragma once

#include <RealityRenderCore/RDG/RdgBufferId.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RendererContext;

// A structured buffer that stays from frame to frame and of which the CPU changes some elements: only those are sent.
// It keeps a copy in memory, which the CPU can read and with which the buffer grows. It is written in the queue of the
// GPU, in order with its previous uses, so one copy there is enough. See DynamicBuffer for what changes completely.
//
// Ownership: GpuScene. Threads: the Render Thread.
class PersistentBuffer
{
public:
    // stride: of the elements, a multiple of 4. nullptr, with the reason logged, if it could not be created.
    static std::unique_ptr<PersistentBuffer> Create(const RendererContext& context, std::string name,
                                                    std::uint32_t stride, std::uint32_t capacity);

    PersistentBuffer(const PersistentBuffer&) = delete;
    PersistentBuffer& operator=(const PersistentBuffer&) = delete;

    // Only the copy in memory, which gets as large as needed; what is between is zero. data: whole elements. Elements
    // that do not change are not sent, so writing the same again is free for the GPU.
    void Write(std::uint32_t first, std::span<const std::byte> data);

    std::span<const std::byte> GetData() const noexcept { return m_data; }

    // Declares the pass that sends what has changed, if there is anything, with nearby elements in one copy. Always
    // returns the id with which readers declare it. At most once for each graph. Invalid, and nothing is declared, if
    // the buffer could not grow, which is logged: draw nothing.
    rendercore::RdgBufferId AddUploadPass(rendercore::RenderGraph& graph);

    // In the ShaderResource state outside of the graph. It changes when it grows: ask for it after AddUploadPass.
    nvrhi::IBuffer* Get() const noexcept { return m_buffer.Get(); }

    // Bytes that the last AddUploadPass sends.
    std::uint64_t GetUploadedBytes() const noexcept { return m_uploadedBytes; }

private:
    // Elements that the GPU does not have yet.
    struct DirtyRange
    {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    PersistentBuffer(const RendererContext& context, std::string name, std::uint32_t stride) noexcept;

    const RendererContext& m_context;
    std::string m_name;
    std::uint32_t m_stride;
    std::uint32_t m_capacity = 0;
    nvrhi::BufferHandle m_buffer;
    std::vector<std::byte> m_data;
    std::vector<DirtyRange> m_dirty; // Merged by AddUploadPass.
    std::vector<DirtyRange> m_uploading; // Those of the pass, until the graph has been executed.
    std::uint64_t m_uploadedBytes = 0;
};

} // namespace reality::renderer
