#pragma once

#include "GpuScene/RangeAllocator.h"

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace reality::rhi
{
class ResourceUploader;
}

namespace reality::renderer
{

struct RendererContext;

// One buffer with the data of many assets, which are written once and then only read: the indices of all the meshes, or
// their tables. This is what lets one command draw several meshes. When it is full it doubles its size, and the GPU
// copies the contents.
//
// A range is free again at once when it is released: the copies and the draws go to the same queue, in order, and NVRHI
// puts the barriers between them. Within the same rhi::ResourceUploader::Submit, release before adding, never the
// opposite: the same bytes would be written twice.
//
// Ownership: MeshTables. Threads: the Render Thread.
class GeometryPool
{
public:
    // capacity: elements at the start, not zero. stride: a multiple of 4. The buffer is an index buffer, always in that
    // state, or a structured one, always in ShaderResource. With RendererContext::isRayTracing an index buffer is both
    // things, always in the two states. nullptr, with the reason logged, if it failed.
    static std::unique_ptr<GeometryPool> Create(const RendererContext& context, std::string name, std::uint32_t stride,
                                                std::uint32_t capacity, bool isIndexBuffer);

    GeometryPool(const GeometryPool&) = delete;
    GeometryPool& operator=(const GeometryPool&) = delete;

    // The first element of a new range with data, which are whole elements, not empty. Nothing, with the reason logged,
    // if the buffer could not grow or be written.
    std::optional<std::uint32_t> Add(std::span<const std::byte> data, rhi::ResourceUploader& uploader);

    // Add in two steps, for data that depends on its own place, such as the nodes of a tree. Allocate gives a range of
    // count elements, not zero, whose contents are undefined until Write; Write fills it, once in each Submit, with as
    // many elements as data has. Both log the reason of a failure, after which the caller releases the range.
    std::optional<std::uint32_t> Allocate(std::uint32_t count, rhi::ResourceUploader& uploader);
    bool Write(std::uint32_t first, std::span<const std::byte> data, rhi::ResourceUploader& uploader);

    // The numbers of an Add or of an Allocate.
    void Release(std::uint32_t first, std::uint32_t count);

    // It changes when it grows: ask for it after every load of assets.
    nvrhi::IBuffer* Get() const noexcept { return m_buffer.Get(); }

    std::uint32_t GetUsedCount() const noexcept { return m_ranges.GetUsedCount(); }

private:
    GeometryPool(const RendererContext& context, std::string name, std::uint32_t stride, std::uint32_t capacity,
                 bool isIndexBuffer);

    nvrhi::BufferHandle CreateBuffer(std::uint32_t capacity) const;

    const RendererContext& m_context;
    std::string m_name;
    std::uint32_t m_stride;
    bool m_isIndexBuffer;
    RangeAllocator m_ranges;
    nvrhi::BufferHandle m_buffer;
};

} // namespace reality::renderer
