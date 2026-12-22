#pragma once

#include <nvrhi/nvrhi.h>

// A buffer without a GPU, to import into graphs that are only compiled.
class FakeBuffer final : public nvrhi::IBuffer
{
public:
    FakeBuffer()
    {
        m_desc.byteSize = 256;
        m_desc.initialState = nvrhi::ResourceStates::ShaderResource;
        m_desc.keepInitialState = true;
    }

    const nvrhi::BufferDesc& getDesc() const override { return m_desc; }
    nvrhi::GpuVirtualAddress getGpuVirtualAddress() const override { return 0; }
    unsigned long AddRef() override { return 1; }
    unsigned long Release() override { return 1; }
    unsigned long GetRefCount() override { return 1; }

private:
    nvrhi::BufferDesc m_desc;
};
