#include <RealityRenderCore/RDG/RenderGraph.h>

#include <RealityCore/Assert/Assert.h>

namespace reality::rendercore
{

namespace
{

void CheckImportStates(const RdgExternalStates& states, bool keepInitialState)
{
    const bool tracked = states.before == nvrhi::ResourceStates::Unknown &&
                         states.after == nvrhi::ResourceStates::Unknown;
    [[maybe_unused]] const bool valid =
        tracked ? keepInitialState
                : states.before != nvrhi::ResourceStates::Unknown &&
                      states.after != nvrhi::ResourceStates::Unknown && !keepInitialState;
    REALITY_ASSERT(valid);
}

} // namespace

RenderGraph::RenderGraph() = default;
RenderGraph::~RenderGraph() = default;

void RenderGraph::Reset()
{
    m_passes.clear();
    m_resources.clear();
    m_accesses.clear();
    m_colorAttachments.clear();
}

RdgTextureId RenderGraph::CreateTexture(const char* name, const RdgTextureDesc& desc)
{
    REALITY_ASSERT(desc.format != nvrhi::Format::UNKNOWN);
    REALITY_ASSERT(desc.width > 0 && desc.height > 0 && desc.depth > 0);
    REALITY_ASSERT(desc.arraySize > 0 && desc.mipLevels > 0 && desc.sampleCount > 0);

    RdgResource& resource = m_resources.emplace_back();
    resource.name = name;
    resource.type = RdgResourceType::Texture;
    resource.texture = desc;
    return static_cast<RdgTextureId>(m_resources.size() - 1);
}

RdgBufferId RenderGraph::CreateBuffer(const char* name, const RdgBufferDesc& desc)
{
    REALITY_ASSERT(desc.byteSize > 0);

    RdgResource& resource = m_resources.emplace_back();
    resource.name = name;
    resource.type = RdgResourceType::Buffer;
    resource.buffer = desc;
    return static_cast<RdgBufferId>(m_resources.size() - 1);
}

RdgTextureId RenderGraph::ImportTexture(const char* name, nvrhi::ITexture& texture,
                                        const RdgExternalStates& states)
{
    for (std::size_t i = 0; i < m_resources.size(); ++i)
    {
        if (m_resources[i].externalTexture == &texture)
        {
            const bool importedOnce = false;
            REALITY_ASSERT(importedOnce);
            return static_cast<RdgTextureId>(i);
        }
    }
    const nvrhi::TextureDesc& desc = texture.getDesc();
    CheckImportStates(states, desc.keepInitialState);

    RdgResource& resource = m_resources.emplace_back();
    resource.name = name;
    resource.type = RdgResourceType::Texture;
    resource.texture.width = desc.width;
    resource.texture.height = desc.height;
    resource.texture.depth = desc.depth;
    resource.texture.arraySize = desc.arraySize;
    resource.texture.mipLevels = desc.mipLevels;
    resource.texture.sampleCount = desc.sampleCount;
    resource.texture.format = desc.format;
    resource.texture.dimension = desc.dimension;
    resource.texture.isTypeless = desc.isTypeless;
    resource.externalTexture = &texture;
    resource.externalStates = states;
    return static_cast<RdgTextureId>(m_resources.size() - 1);
}

RdgBufferId RenderGraph::ImportBuffer(const char* name, nvrhi::IBuffer& buffer, const RdgExternalStates& states)
{
    for (std::size_t i = 0; i < m_resources.size(); ++i)
    {
        if (m_resources[i].externalBuffer == &buffer)
        {
            const bool importedOnce = false;
            REALITY_ASSERT(importedOnce);
            return static_cast<RdgBufferId>(i);
        }
    }
    const nvrhi::BufferDesc& desc = buffer.getDesc();
    // Volatile and CPU visible buffers have no states.
    REALITY_ASSERT(!desc.isVolatile && desc.cpuAccess == nvrhi::CpuAccessMode::None);
    CheckImportStates(states, desc.keepInitialState);

    RdgResource& resource = m_resources.emplace_back();
    resource.name = name;
    resource.type = RdgResourceType::Buffer;
    resource.buffer.byteSize = desc.byteSize;
    resource.buffer.structStride = desc.structStride;
    resource.buffer.format = desc.format;
    resource.buffer.hasRawViews = desc.canHaveRawViews;
    resource.externalBuffer = &buffer;
    resource.externalStates = states;
    return static_cast<RdgBufferId>(m_resources.size() - 1);
}

RdgAccelStructId RenderGraph::ImportAccelStruct(const char* name, nvrhi::rt::IAccelStruct& accelStruct)
{
    for (std::size_t i = 0; i < m_resources.size(); ++i)
    {
        if (m_resources[i].externalAccelStruct == &accelStruct)
        {
            const bool importedOnce = false;
            REALITY_ASSERT(importedOnce);
            return static_cast<RdgAccelStructId>(i);
        }
    }
    REALITY_ASSERT(accelStruct.getDesc().isTopLevel);

    RdgResource& resource = m_resources.emplace_back();
    resource.name = name;
    resource.type = RdgResourceType::AccelStruct;
    resource.externalAccelStruct = &accelStruct;
    return static_cast<RdgAccelStructId>(m_resources.size() - 1);
}

RdgPassBuilder RenderGraph::AddPass(const char* name, RdgPassKind kind)
{
    RdgPass& pass = m_passes.emplace_back();
    pass.name = name;
    pass.kind = kind;
    pass.firstAccess = static_cast<std::uint32_t>(m_accesses.size());
    pass.firstColor = static_cast<std::uint32_t>(m_colorAttachments.size());
    return RdgPassBuilder(*this, static_cast<RdgPassId>(m_passes.size() - 1));
}

} // namespace reality::rendercore
