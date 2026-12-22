// MeshResources without a GPU, for the tests of what reads them: it replaces, when the test is linked, every function
// of the one of the library, which the GPU tests use.
#include "Resources/MeshResources.h"

#include <RealityCore/Assets/MeshView.h>

#include <nvrhi/nvrhi.h>

#include <utility>

namespace
{

// Only its address matters.
class FakeIndexBuffer final : public nvrhi::RefCounter<nvrhi::IBuffer>
{
public:
    const nvrhi::BufferDesc& getDesc() const override { return m_desc; }
    nvrhi::GpuVirtualAddress getGpuVirtualAddress() const override { return 0; }

private:
    nvrhi::BufferDesc m_desc;
};

} // namespace

namespace reality::renderer
{

MeshResources::MeshResources(const RendererContext& context) noexcept
    : m_context(context)
{
}

MeshResources::~MeshResources() = default;

bool MeshResources::Load(core::AssetId id, const core::MeshView& view, rhi::ResourceUploader&)
{
    static_cast<void>(m_context);
    std::vector<GpuMeshLod> lods;
    for (std::uint32_t i = 0; i < view.GetLods().size(); ++i)
    {
        GpuMeshLod& lod = lods.emplace_back();
        lod.vertexBufferIndex = rhi::BindlessBufferIndex{static_cast<std::uint32_t>(10 * (m_meshes.size() + 1) + i)};
        lod.attributesOffset = 100;
        lod.colorsOffset = 200;
        lod.indexBuffer = nvrhi::BufferHandle::Create(new FakeIndexBuffer());
        lod.indexFormat = view.GetStreams(i).m_indexStride == 2 ? nvrhi::Format::R16_UINT : nvrhi::Format::R32_UINT;
        const std::span<const core::MeshSubmesh> submeshes = view.GetSubmeshes(i);
        lod.submeshes.assign(submeshes.begin(), submeshes.end());
    }
    return m_meshes.emplace(id.m_value, std::move(lods)).second;
}

void MeshResources::Release(core::AssetId id)
{
    m_meshes.erase(id.m_value);
}

std::span<const GpuMeshLod> MeshResources::Find(core::AssetId id) const noexcept
{
    const auto found = m_meshes.find(id.m_value);
    return found != m_meshes.end() ? std::span<const GpuMeshLod>(found->second) : std::span<const GpuMeshLod>();
}

} // namespace reality::renderer
