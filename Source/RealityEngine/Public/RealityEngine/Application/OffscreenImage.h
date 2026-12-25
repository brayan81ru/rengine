#pragma once

#include <RealityRHI/Platform/Extent2D.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reality::engine
{

// The result of an OffscreenViewProxy, in the memory of the CPU.
struct OffscreenImage
{
    std::uint64_t m_request = 0; // OffscreenViewProxy::m_request.
    rhi::Extent2D m_extent{};

    // RGBA of 8 bits in sRGB, opaque, by rows from the top without padding: what renderer::ImGuiTextureUpdate takes. Empty:
    // it could not be drawn, with the reason logged, and asking for it again would fail too.
    std::vector<std::byte> m_pixels{};
};

} // namespace reality::engine
