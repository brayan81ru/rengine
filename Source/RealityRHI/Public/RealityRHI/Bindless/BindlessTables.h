#pragma once

#include <RealityRHI/Bindless/BindlessBufferIndex.h>
#include <RealityRHI/Bindless/BindlessIndexAllocator.h>
#include <RealityRHI/Bindless/BindlessTextureIndex.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace reality::rhi
{

class Device;
class FramesInFlight;

// The global tables of textures and buffers that shaders read by index, one for each type. An index does
// not change while its resource is in the table, so it can be stored in GPU data such as materials.
// Shaders declare them with Shaders/Bindless/Bindless.hlsli.
//
// Read only views. Samplers go in regular binding sets, because the validation of NVRHI rejects them in
// tables of a fixed type; so does everything written by shaders.
//
// CVars, read once by Create. Both are StartupOnly:
// - r.Bindless.MaxTextures: size of the table of textures, counting the invalid index. Defaults to 65536.
// - r.Bindless.MaxBuffers: the same for buffers. Defaults to 16384.
// Each is limited to half of DeviceCaps::maxBindlessTextures or maxBindlessBuffers, with a warning if it
// was reduced: those limits also count regular bindings, and both tables share one of them. The size is
// fixed because NVRHI on Vulkan reserves it whole when it creates the table.
//
// States: NVRHI does not track what is read through a table. When the GPU reads a resource, it must be in
// the ShaderResource state: either with that initial state and automatic tracking, see ResourceUploader,
// or because whoever writes it requests the transition before the reading pass.
//
// Ownership: whoever owns the Device; one is enough. It keeps a reference to every resource it contains,
// until the GPU can no longer read it after its Release.
// Lifetime: the Device must outlive it.
// Threads: Create, BeginFrame and the destructor on the thread that submits to the Device, see its
// rules. The rest is safe from any thread, also while the GPU reads the tables.
class BindlessTables
{
public:
    // Descriptor sets of the tables. They must match Bindless.hlsli.
    static constexpr std::uint32_t kTextureSet = 0;
    static constexpr std::uint32_t kBufferSet = 1;
    // Set of the first binding layout added to a pipeline after AddLayouts.
    static constexpr std::uint32_t kFirstRegularSet = 2;

    // nullptr, with the reason logged, if they could not be created.
    static std::unique_ptr<BindlessTables> Create(Device& device);

    // Waits for the GPU, because NVRHI does not keep a table alive while it is in use. No command list
    // that uses the tables may be executed afterwards.
    ~BindlessTables();

    BindlessTables(const BindlessTables&) = delete;
    BindlessTables& operator=(const BindlessTables&) = delete;

    // Adds a view of the texture. The same texture may be added several times, such as once for each mip.
    // - subresources: what the shader sees; the default is everything.
    // - dimension: Unknown means the one of the texture. It decides which array of Bindless.hlsli can
    //   read the index: using another one is undefined behavior. Only Texture2D or Texture3D of that
    //   same dimension, Texture2DArray also of a cube or cube array, and TextureCube of a cube with six
    //   layers: this is what the validation of NVRHI accepts. So a layer of a 2D array cannot be seen
    //   as Texture2D, and a cube array only as Texture2DArray.
    //
    // Invalid, with the reason logged, if the table is full, the subresources do not exist, or the
    // texture was created without isShaderResource or is not compatible with the dimension.
    //
    // There is no way to replace the resource of an index: the GPU could be reading it. Add the new one,
    // update the data that has the index, and release the old one.
    BindlessTextureIndex Add(nvrhi::ITexture& texture,
                             nvrhi::TextureSubresourceSet subresources = nvrhi::AllSubresources,
                             nvrhi::TextureDimension dimension = nvrhi::TextureDimension::Unknown);

    // Adds the whole buffer, which shaders read as a ByteAddressBuffer. Parts of a buffer are not
    // supported: put the offset in the data that has the index.
    //
    // Invalid, with the reason logged, if the table is full, or the buffer is volatile, was created
    // without canHaveRawViews or has 4 GiB or more: shaders address it with 32 bits.
    BindlessBufferIndex Add(nvrhi::IBuffer& buffer);

    // Gives the index back. Invalid does nothing; an index that is not in the table, or was already
    // released, is a programming error (asserted; otherwise ignored).
    //
    // Everything submitted before the end of the current frame may still use the index. Neither the index
    // nor the memory of the resource is reused until the GPU finishes those frames, which takes up to
    // FramesInFlight::kMaxCount + 1 calls to BeginFrame.
    void Release(BindlessTextureIndex index);
    void Release(BindlessBufferIndex index);

    // After every successful FramesInFlight::Begin, before submitting anything. Frees what was released
    // and is no longer in use. Without it, released indices are never reused.
    void BeginFrame(const FramesInFlight& frames);

    // Adds the layouts of the tables to a pipeline description, or the tables to a state, in the order of
    // their sets. Call them before adding any other (asserted: empty): NVRHI numbers the sets by their
    // position. Both are always there, even if the shaders use only one.
    //
    // The rest of the layouts must leave registerSpaceIsDescriptorSet off, because with it NVRHI moves the
    // tables behind the regular sets. Without it, the validation of NVRHI requires that regular layouts of
    // the same pipeline do not repeat slots, even though they are in different sets.
    void AddLayouts(nvrhi::BindingLayoutVector& layouts) const;
    void AddSets(nvrhi::BindingSetVector& sets) const;

    // Sizes in effect, counting the invalid index.
    std::uint32_t GetTextureCapacity() const noexcept { return m_textures.indices.GetCapacity(); }
    std::uint32_t GetBufferCapacity() const noexcept { return m_buffers.indices.GetCapacity(); }

private:
    struct Table
    {
        explicit Table(std::uint32_t capacity);

        BindlessIndexAllocator indices;
        nvrhi::BindingLayoutHandle layout;
        nvrhi::DescriptorTableHandle descriptors;
        std::vector<nvrhi::ResourceHandle> resources; // By index. Grows with the highest one in use.
        bool isFullReported = false; // So a full table is logged once, until there is room again.
    };

    BindlessTables(Device& device, std::uint32_t textureCapacity, std::uint32_t bufferCapacity);

    // The rest of Add and Release for both types. They lock m_mutex.
    // item is complete except for the slot. kInvalidIndex if it failed.
    std::uint32_t Add(Table& table, nvrhi::BindingSetItem item);
    void Release(Table& table, std::uint32_t index);

    Device& m_device;
    std::mutex m_mutex; // Protects everything in both tables except the layouts and capacities.
    Table m_textures;
    Table m_buffers;
};

} // namespace reality::rhi
