#include <RealityRenderCore/Bindings/BindingSetCache.h>

#include "../RenderCoreLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <functional>
#include <utility>

namespace reality::rendercore
{

namespace
{

core::CVar<std::int32_t> CVarRetainedFrames("r.BindingSets.RetainedFrames", 8,
                                            "Frames without use after which a binding set is released. At least 1.");

bool AreSame(const nvrhi::BindingSetDesc& a, const nvrhi::BindingSetDesc& b) noexcept
{
    if (a.bindings.size() != b.bindings.size() || a.trackLiveness != b.trackLiveness)
    {
        return false;
    }
    for (std::size_t i = 0; i < a.bindings.size(); ++i)
    {
        // The operator of NVRHI ignores the element of the array.
        if (a.bindings[i] != b.bindings[i] || a.bindings[i].arrayElement != b.bindings[i].arrayElement)
        {
            return false;
        }
    }
    return true;
}

std::size_t GetHash(const nvrhi::BindingSetDesc& desc, const nvrhi::IBindingLayout& layout) noexcept
{
    std::size_t hash = std::hash<const void*>{}(&layout);
    for (const nvrhi::BindingSetItem& item : desc.bindings)
    {
        nvrhi::hash_combine(hash, item);
        nvrhi::hash_combine(hash, item.arrayElement);
    }
    return hash;
}

} // namespace

BindingSetCache::BindingSetCache(rhi::Device& device)
    : m_device(device)
{
}

nvrhi::IBindingSet* BindingSetCache::Get(const nvrhi::BindingSetDesc& desc, nvrhi::IBindingLayout& layout)
{
    const std::size_t hash = GetHash(desc, layout);
    const auto [first, last] = m_entries.equal_range(hash);
    for (auto found = first; found != last; ++found)
    {
        Entry& entry = found->second;
        if (entry.layout.Get() == &layout && AreSame(entry.desc, desc))
        {
            entry.lastUsedFrame = m_frame;
            return entry.set.Get();
        }
    }
    try
    {
        Entry entry;
        entry.desc = desc;
        entry.layout = &layout;
        entry.set = m_device.GetNvrhi().createBindingSet(desc, &layout);
        entry.lastUsedFrame = m_frame;
        if (!entry.set)
        {
            REALITY_LOG(LogRenderCore, Error, "Creating a binding set of {} items failed", desc.bindings.size());
            return nullptr;
        }
        return m_entries.emplace(hash, std::move(entry))->second.set.Get();
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRenderCore, Error, "Creating a binding set failed: {}", error.what());
        return nullptr;
    }
}

void BindingSetCache::BeginFrame()
{
    ++m_frame;
    const auto retained = static_cast<std::uint64_t>(std::max(CVarRetainedFrames.Get(), 1));
    std::erase_if(m_entries, [&](const auto& item) { return m_frame - item.second.lastUsedFrame > retained; });
}

} // namespace reality::rendercore
