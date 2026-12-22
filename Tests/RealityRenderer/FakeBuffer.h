#pragma once

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <vector>

// A buffer in memory, for the parts of the renderer that are tested without a device: FakeGpuFactory.cpp creates them
// and FakeResourceUploader.cpp writes them.
class FakeBuffer final : public nvrhi::RefCounter<nvrhi::IBuffer>
{
public:
    explicit FakeBuffer(const nvrhi::BufferDesc& desc)
        : bytes(static_cast<std::size_t>(desc.byteSize))
        , m_desc(desc)
    {
    }

    const nvrhi::BufferDesc& getDesc() const override { return m_desc; }
    nvrhi::GpuVirtualAddress getGpuVirtualAddress() const override { return 0; }

    std::vector<std::byte> bytes;

private:
    nvrhi::BufferDesc m_desc;
};
