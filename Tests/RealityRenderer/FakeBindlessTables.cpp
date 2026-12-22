// The functions of rhi::BindlessTables that the resources of the renderer use, without a GPU nor an object: see
// FakeRendererContext. They replace, when the test is linked, those of the library.
#include "FakeBindlessTables.h"

#include <RealityRHI/Bindless/BindlessTables.h>

#include <set>

namespace
{

std::set<std::uint32_t>& GetIndices()
{
    static std::set<std::uint32_t> indices;
    return indices;
}

} // namespace

std::size_t FakeBindlessTables::GetBufferCount()
{
    return GetIndices().size();
}

namespace reality::rhi
{

BindlessBufferIndex BindlessTables::Add(nvrhi::IBuffer&)
{
    std::set<std::uint32_t>& indices = GetIndices();
    const std::uint32_t index = indices.empty() ? 1 : *indices.rbegin() + 1;
    indices.insert(index);
    return BindlessBufferIndex{index};
}

void BindlessTables::Release(BindlessBufferIndex index)
{
    GetIndices().erase(static_cast<std::uint32_t>(index));
}

void BindlessTables::AddLayouts(nvrhi::BindingLayoutVector&) const {}

void BindlessTables::AddSets(nvrhi::BindingSetVector&) const {}

} // namespace reality::rhi
