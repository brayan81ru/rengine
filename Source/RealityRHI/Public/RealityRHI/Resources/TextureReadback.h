#pragma once

#include <RealityRHI/Resources/ReadbackTracker.h>
#include <RealityRHI/Resources/TextureSubresourceLayout.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <span>
#include <string>

namespace reality::rhi
{

class Device;

// Brings a 2D region of a texture to the CPU without blocking: screenshots, picking, image tests. Same
// use, ownership, lifetime and threads as BufferReadback.
class TextureReadback
{
public:
    explicit TextureReadback(Device& device, std::string debugName = "Texture readback");

    TextureReadback(const TextureReadback&) = delete;
    TextureReadback& operator=(const TextureReadback&) = delete;

    // Records the copy of a region of one subresource; by default, the whole first one. In a 3D texture
    // the region must have a depth of 1. In compressed formats it must start at the corner of a block and
    // cover whole blocks, except at the edges of the mip level.
    //
    // The command list and the state of the source follow the rules of BufferReadback::Record.
    //
    // false, with the reason logged and nothing recorded, if the region is not valid, the source is
    // multisampled or its format has both depth and stencil, there is no memory, or the previous copy
    // has not finished.
    bool Record(nvrhi::ICommandList& commandList, nvrhi::ITexture& source,
                const nvrhi::TextureSlice& region = {});

    // Required after executing the command list given to Record (asserted).
    void MarkSubmitted(nvrhi::CommandQueue queue) { m_tracker.MarkSubmitted(queue); }

    // Whether Read can be called. Never blocks.
    bool IsReady() const { return m_tracker.IsReady(); }

    // Layout of the last recorded copy, and of what Read writes.
    const TextureSubresourceLayout& GetLayout() const noexcept { return m_layout; }

    // Copies the texels in the format of the source, without padding between rows, at the start of
    // destination. It can be repeated until the next Record.
    //
    // false, with the reason logged and nothing copied, if it is not ready or destination is smaller
    // than GetLayout().GetByteSize().
    bool Read(std::span<std::byte> destination);

    // Abandons the current copy, if any. Required if its command list will not be executed.
    void Reset();

private:
    Device& m_device;
    std::string m_debugName;
    ReadbackTracker m_tracker;
    // One subresource with the size of the region, rounded up to whole blocks. Reused while the size and
    // the format do not change.
    nvrhi::StagingTextureHandle m_texture;
    TextureSubresourceLayout m_layout;
};

} // namespace reality::rhi
