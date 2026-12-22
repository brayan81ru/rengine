#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

// A heap without memory.
class FakeHeap final : public nvrhi::IHeap
{
public:
    explicit FakeHeap(std::uint64_t capacity) { m_desc.capacity = capacity; }

    const nvrhi::HeapDesc& getDesc() override { return m_desc; }
    unsigned long AddRef() override { return 1; }
    unsigned long Release() override { return 1; }
    unsigned long GetRefCount() override { return 1; }

private:
    nvrhi::HeapDesc m_desc;
};
