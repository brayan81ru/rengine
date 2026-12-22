#pragma once

#include "ITransientBackend.h"

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

// The resources of NVRHI. They never have keepInitialState: they start at RdgAccessRules::kDiscardedState
// in each graph.
class NvrhiTransientBackend final : public ITransientBackend
{
public:
    explicit NvrhiTransientBackend(rhi::Device& device) noexcept
        : m_device(device)
    {
    }

    bool CreateVirtual(const TransientKey& key, const char* name, TransientResource& resource,
                       TransientFootprint& footprint) override;
    bool CreateCommitted(const TransientKey& key, const char* name, TransientResource& resource,
                         std::uint64_t& byteSize) override;
    nvrhi::HeapHandle CreateHeap(std::uint64_t capacity) override;
    bool Bind(const TransientResource& resource, nvrhi::IHeap& heap, std::uint64_t offset) override;

private:
    rhi::Device& m_device;
};

} // namespace reality::rendercore
