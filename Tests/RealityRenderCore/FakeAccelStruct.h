#pragma once

#include <nvrhi/nvrhi.h>

// A top level acceleration structure without a GPU, to import into graphs that are only compiled.
class FakeAccelStruct final : public nvrhi::rt::IAccelStruct
{
public:
    FakeAccelStruct()
    {
        m_desc.isTopLevel = true;
        m_desc.topLevelMaxInstances = 1;
    }

    const nvrhi::rt::AccelStructDesc& getDesc() const override { return m_desc; }
    bool isCompacted() const override { return false; }
    uint64_t getDeviceAddress() const override { return 0; }
    unsigned long AddRef() override { return 1; }
    unsigned long Release() override { return 1; }
    unsigned long GetRefCount() override { return 1; }

private:
    nvrhi::rt::AccelStructDesc m_desc;
};
