#pragma once

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::rhi
{

class Device;
struct TextureSubresourceData;

// Fills buffers and textures from CPU memory, many in each submission. For assets and other data that
// lives longer than a frame; what changes every frame goes in the command list that uses it, with
// ICommandList::writeBuffer or volatile buffers.
//
// Resources are created directly with NVRHI, which also tracks their states. The ones given here must
// have automatic state tracking, with the state in which they are normally used:
//
//   desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
//
// They return to that state at the end of the upload, so bindless tables, whose states NVRHI does not
// track, can use them. Common is rejected: on Vulkan it neither makes the data visible to later reads
// nor is a layout that a texture can return to.
//
// The same bytes or the same subresource must not be written twice between two Submits: NVRHI puts no
// barrier between consecutive copies to one resource, so either could win.
//
// All the work goes to the graphics queue. NVRHI does not transfer the ownership of resources between
// queue families, which uploading on the copy queue would need.
//
// CVars:
// - r.Upload.ChunkSize: KiB of each staging buffer; larger writes get their own. Defaults to 4096, at
//   least 64. Read when a command list is created: at first, and after releasing one.
// - r.Upload.MaxRetainedMemory: MiB of staging memory kept for the next uploads. Read by every Submit,
//   which releases all of it if there is more, as soon as the GPU finishes. Defaults to 64, at least 0.
//
// Ownership: whoever loads the resources. There may be several, such as one for each loading thread.
// Lifetime: the Device must outlive it. The data is copied before each function returns, and NVRHI
// keeps the resources alive until the GPU finishes.
// Threads: one at a time. Uploading is allowed on any thread; Submit and the destructor only on the
// thread that submits to the Device, see its rules.
class ResourceUploader
{
public:
    explicit ResourceUploader(Device& device);

    // Submits what is pending: NVRHI would leak a command list that was opened and never executed.
    ~ResourceUploader();

    ResourceUploader(const ResourceUploader&) = delete;
    ResourceUploader& operator=(const ResourceUploader&) = delete;

    // Writes data at offset, in bytes. Both the offset and the size must be multiples of 4: NVRHI rounds
    // small writes up, which would read beyond the data and overwrite what follows. Empty data does
    // nothing.
    //
    // false, with the reason logged and nothing written, if the range or the buffer is not valid:
    // volatile, with CPU access, or without the state tracking explained above.
    bool UploadBuffer(nvrhi::IBuffer& buffer, std::span<const std::byte> data, std::uint64_t offset = 0);

    // Writes one whole subresource. The others keep their contents, or stay undefined if they were
    // never written.
    //
    // false, with the reason logged and nothing written, if the subresource does not exist, there are
    // too few texels for its pitches, or the texture is not valid: multisampled, with a depth or stencil
    // format, a block size that is not a power of two (RGB32: NVRHI would misalign its staging memory)
    // or without the state tracking explained above.
    bool UploadTexture(nvrhi::ITexture& texture, const TextureSubresourceData& data);

    // Ticket 7.1. Copies the first bytes of a buffer to another one, on the GPU: to grow a buffer without keeping its
    // contents in memory. The source may have writes pending. The rules of UploadBuffer apply to both, and writing
    // the copied bytes of the destination before the next Submit counts as writing them twice. size: a multiple of 4.
    //
    // false, with the reason logged and nothing recorded, if it does not fit in one of them, they are the same one, or
    // one is not valid.
    bool CopyBuffer(nvrhi::IBuffer& destination, nvrhi::IBuffer& source, std::uint64_t size);

    // Bytes written since the last Submit. Their staging memory is not free until the GPU finishes with
    // them: whoever loads a lot submits every so often.
    std::uint64_t GetPendingBytes() const noexcept { return m_pendingBytes; }

    // Executes the pending writes; without any, does nothing. Command lists executed later on the
    // graphics queue see them without waiting for anything.
    //
    // Until then, no other command list may record a use of the same resources: NVRHI only learns that
    // a texture has contents when the list that writes it is executed, and would discard them.
    //
    // false, with the reason logged, if it failed: the contents of those resources are undefined. A lost
    // device is not detected here (NVRHI ignores it), but by Device::WaitIdle or FramesInFlight::Begin.
    bool Submit();

private:
    // Creates the command list if there is none and opens it if it is not open.
    bool EnsureOpen();

    Device& m_device;
    nvrhi::CommandListHandle m_commandList; // Null until needed, and after releasing its memory.
    std::uint64_t m_pendingBytes = 0;
    bool m_isOpen = false;
};

} // namespace reality::rhi
