#include <RealityRHI/Bindless/BindlessTables.h>

#include "RhiLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>

#include <algorithm>
#include <exception>
#include <limits>

namespace reality::rhi
{

namespace
{

core::CVar<std::int32_t> CVarMaxTextures("r.Bindless.MaxTextures", 65536,
                                         "Size of the bindless table of textures.",
                                         core::CVarFlags::StartupOnly);

core::CVar<std::int32_t> CVarMaxBuffers("r.Bindless.MaxBuffers", 16384,
                                        "Size of the bindless table of buffers.",
                                        core::CVarFlags::StartupOnly);

// The invalid index and at least one that can be given.
constexpr std::uint32_t kMinCapacity = 2;

std::uint32_t ClampCapacity(const core::CVar<std::int32_t>& cvar, const char* name,
                            std::uint32_t deviceMax)
{
    const auto requested = static_cast<std::uint32_t>(std::max(cvar.Get(), 0));
    // The limits of the device also count the regular bindings, and both tables share one of them.
    const std::uint32_t capacity = std::min(requested, deviceMax / 2);
    if (capacity < requested)
    {
        REALITY_LOG(LogRHI, Warning, "{} reduced from {} to {}, half of what the device allows", name,
                    requested, capacity);
    }
    return capacity;
}

bool IsArray(nvrhi::TextureDimension dimension) noexcept
{
    using nvrhi::TextureDimension;
    return dimension == TextureDimension::Texture1DArray || dimension == TextureDimension::Texture2DArray ||
           dimension == TextureDimension::TextureCube || dimension == TextureDimension::TextureCubeArray ||
           dimension == TextureDimension::Texture2DMSArray;
}

// Whether a view of that many layers can be read through the array of Bindless.hlsli of the dimension.
// Only what both Vulkan and the validation of NVRHI accept, so it does not depend on the configuration.
bool IsCompatible(nvrhi::TextureDimension texture, nvrhi::TextureDimension view,
                  nvrhi::ArraySlice layers) noexcept
{
    using nvrhi::TextureDimension;
    const bool isCube =
        texture == TextureDimension::TextureCube || texture == TextureDimension::TextureCubeArray;
    switch (view)
    {
    case TextureDimension::Texture2D:
    case TextureDimension::Texture3D:
        return texture == view;
    case TextureDimension::Texture2DArray:
        return texture == view || isCube;
    case TextureDimension::TextureCube:
        return texture == view && layers == 6;
    default:
        return false;
    }
}

} // namespace

BindlessTables::Table::Table(std::uint32_t capacity)
    : indices(capacity)
{
}

BindlessTables::BindlessTables(Device& device, std::uint32_t textureCapacity,
                               std::uint32_t bufferCapacity)
    : m_device(device)
    , m_textures(textureCapacity)
    , m_buffers(bufferCapacity)
{
}

std::unique_ptr<BindlessTables> BindlessTables::Create(Device& device)
{
    const DeviceCaps& caps = device.GetCaps();
    const std::uint32_t textureCapacity =
        ClampCapacity(CVarMaxTextures, "r.Bindless.MaxTextures", caps.maxBindlessTextures);
    const std::uint32_t bufferCapacity =
        ClampCapacity(CVarMaxBuffers, "r.Bindless.MaxBuffers", caps.maxBindlessBuffers);
    if (textureCapacity < kMinCapacity || bufferCapacity < kMinCapacity)
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot create bindless tables of {} textures and {} buffers: at least {} of each",
                    textureCapacity, bufferCapacity, kMinCapacity);
        return nullptr;
    }

    try
    {
        std::unique_ptr<BindlessTables> tables(
            new BindlessTables(device, textureCapacity, bufferCapacity));
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        const auto createTable = [&nvrhiDevice](Table& table, const nvrhi::BindingLayoutItem& type)
        {
            table.layout = nvrhiDevice.createBindlessLayout(
                nvrhi::BindlessLayoutDesc()
                    .setVisibility(nvrhi::ShaderType::All)
                    .setMaxCapacity(table.indices.GetCapacity())
                    .addRegisterSpace(type));
            if (table.layout)
            {
                table.descriptors = nvrhiDevice.createDescriptorTable(table.layout);
            }
            return table.descriptors != nullptr;
        };
        if (!createTable(tables->m_textures, nvrhi::BindingLayoutItem::Texture_SRV(0)) ||
            !createTable(tables->m_buffers, nvrhi::BindingLayoutItem::RawBuffer_SRV(0)))
        {
            REALITY_LOG(LogRHI, Error, "Creating the bindless tables failed");
            return nullptr;
        }
        REALITY_LOG(LogRHI, Info, "Bindless tables: {} textures, {} buffers", textureCapacity,
                    bufferCapacity);
        return tables;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Creating the bindless tables failed: {}", error.what());
        return nullptr;
    }
}

BindlessTables::~BindlessTables()
{
    m_device.WaitIdle();
}

BindlessTextureIndex BindlessTables::Add(nvrhi::ITexture& texture,
                                         nvrhi::TextureSubresourceSet subresources,
                                         nvrhi::TextureDimension dimension)
{
    const nvrhi::TextureDesc& desc = texture.getDesc();
    if (dimension == nvrhi::TextureDimension::Unknown)
    {
        dimension = desc.dimension;
    }

    // Checked here: NVRHI clamps what is out of range, and overflows with AllMipLevels after mip 0.
    const nvrhi::MipLevel baseMip = subresources.baseMipLevel;
    const nvrhi::ArraySlice baseSlice = subresources.baseArraySlice;
    const std::uint32_t layerCount = IsArray(desc.dimension) ? desc.arraySize : 1;
    const bool hasMips =
        baseMip < desc.mipLevels && subresources.numMipLevels != 0 &&
        (subresources.numMipLevels == nvrhi::TextureSubresourceSet::AllMipLevels ||
         subresources.numMipLevels <= desc.mipLevels - baseMip);
    const bool hasSlices =
        baseSlice < layerCount && subresources.numArraySlices != 0 &&
        (subresources.numArraySlices == nvrhi::TextureSubresourceSet::AllArraySlices ||
         subresources.numArraySlices <= layerCount - baseSlice);
    if (!hasMips || !hasSlices)
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot add texture '{}' to the bindless table: it has no such subresources",
                    desc.debugName);
        return BindlessTextureIndex::Invalid;
    }
    subresources.numMipLevels = std::min(subresources.numMipLevels, desc.mipLevels - baseMip);
    subresources.numArraySlices = std::min(subresources.numArraySlices, layerCount - baseSlice);

    if (!desc.isShaderResource || !IsCompatible(desc.dimension, dimension, subresources.numArraySlices))
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot add texture '{}' to the bindless table: it needs isShaderResource and a view "
                    "that Bindless.hlsli can read, compatible with the texture and its {} layers",
                    desc.debugName, subresources.numArraySlices);
        return BindlessTextureIndex::Invalid;
    }

    return BindlessTextureIndex{Add(m_textures, nvrhi::BindingSetItem::Texture_SRV(
                                                    0, &texture, nvrhi::Format::UNKNOWN, subresources,
                                                    dimension))};
}

BindlessBufferIndex BindlessTables::Add(nvrhi::IBuffer& buffer)
{
    const nvrhi::BufferDesc& desc = buffer.getDesc();
    if (desc.isVolatile || !desc.canHaveRawViews ||
        desc.byteSize > std::numeric_limits<std::uint32_t>::max())
    {
        REALITY_LOG(LogRHI, Error,
                    "Cannot add buffer '{}' of {} bytes to the bindless table: it needs canHaveRawViews, "
                    "less than 4 GiB and not be volatile",
                    desc.debugName, desc.byteSize);
        return BindlessBufferIndex::Invalid;
    }
    return BindlessBufferIndex{Add(m_buffers, nvrhi::BindingSetItem::RawBuffer_SRV(0, &buffer))};
}

std::uint32_t BindlessTables::Add(Table& table, nvrhi::BindingSetItem item)
{
    const bool isTextureTable = &table == &m_textures;
    const std::scoped_lock lock(m_mutex);
    const std::uint32_t index = table.indices.Allocate();
    if (index == BindlessIndexAllocator::kInvalidIndex)
    {
        if (!table.isFullReported)
        {
            table.isFullReported = true;
            REALITY_LOG(LogRHI, Error, "The bindless table of {} is full: {} entries, see {}",
                        isTextureTable ? "textures" : "buffers", table.indices.GetCapacity() - 1,
                        isTextureTable ? "r.Bindless.MaxTextures" : "r.Bindless.MaxBuffers");
        }
        return BindlessIndexAllocator::kInvalidIndex;
    }
    table.isFullReported = false;

    try
    {
        item.slot = index;
        if (index >= table.resources.size())
        {
            table.resources.resize(index + 1);
        }
        if (m_device.GetNvrhi().writeDescriptorTable(table.descriptors, item))
        {
            table.resources[index] = item.resourceHandle;
            return index;
        }
        REALITY_LOG(LogRHI, Error, "Writing a bindless descriptor failed");
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Writing a bindless descriptor failed: {}", error.what());
    }
    table.indices.Release(index);
    return BindlessIndexAllocator::kInvalidIndex;
}

void BindlessTables::Release(BindlessTextureIndex index)
{
    Release(m_textures, static_cast<std::uint32_t>(index));
}

void BindlessTables::Release(BindlessBufferIndex index)
{
    Release(m_buffers, static_cast<std::uint32_t>(index));
}

void BindlessTables::Release(Table& table, std::uint32_t index)
{
    if (index == BindlessIndexAllocator::kInvalidIndex)
    {
        return;
    }
    const std::scoped_lock lock(m_mutex);
    table.indices.Release(index);
}

void BindlessTables::BeginFrame(const FramesInFlight& frames)
{
    const std::scoped_lock lock(m_mutex);
    for (Table* table : {&m_textures, &m_buffers})
    {
        // The descriptor stays written, which is valid because nothing reads it until it is written
        // again (partially bound).
        for (const std::uint32_t index : table->indices.BeginFrame(frames.GetFrameNumber()))
        {
            table->resources[index] = nullptr;
        }
    }
}

void BindlessTables::AddLayouts(nvrhi::BindingLayoutVector& layouts) const
{
    REALITY_ASSERT_MSG(layouts.empty(), "The bindless layouts must be the first of the pipeline");
    static_assert(kTextureSet == 0 && kBufferSet == 1 && kFirstRegularSet == 2);
    layouts.push_back(m_textures.layout);
    layouts.push_back(m_buffers.layout);
}

void BindlessTables::AddSets(nvrhi::BindingSetVector& sets) const
{
    REALITY_ASSERT_MSG(sets.empty(), "The bindless tables must be the first of the state");
    sets.push_back(m_textures.descriptors);
    sets.push_back(m_buffers.descriptors);
}

} // namespace reality::rhi
