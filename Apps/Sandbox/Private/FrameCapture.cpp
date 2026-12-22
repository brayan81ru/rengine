#include "FrameCapture.h"

#include "SandboxLog.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <format>
#include <vector>

namespace reality::sandbox
{

namespace
{

core::CVar<std::string> CVarFile("sys.Sandbox.Capture.File", "", "Image (.ppm) to which one frame is saved.");
core::CVar<std::int32_t> CVarFrame("sys.Sandbox.Capture.Frame", 120, "Drawn frame that is saved.");

} // namespace

FrameCapture::FrameCapture(rhi::Device& device)
    : m_readback(device, "Sandbox capture")
    , m_captureFrame(static_cast<std::uint64_t>(std::max(CVarFrame.Get(), 1)))
{
    if (const auto path = core::Paths::FromUtf8(CVarFile.Get()))
    {
        m_file = *path;
    }
}

bool FrameCapture::BeginFrame() noexcept
{
    return !m_file.empty() && ++m_frame == m_captureFrame;
}

void FrameCapture::AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture)
{
    rendercore::RdgPassBuilder pass = graph.AddPass("Capture", rendercore::RdgPassKind::Copy);
    pass.Flags(rendercore::RdgPassFlags::NeverCull);
    pass.Read(texture, rendercore::RdgAccess::CopyRead);
    pass.Execute([this, texture](const rendercore::RdgPassContext& context) {
        nvrhi::ITexture& source = context.GetTexture(texture);
        m_format = source.getDesc().format;
        m_isRecorded = m_readback.Record(context.GetCommandList(), source);
    });
}

void FrameCapture::MarkSubmitted()
{
    if (m_isRecorded)
    {
        m_readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        m_isRecorded = false;
        m_isSubmitted = true;
    }
}

void FrameCapture::Poll()
{
    if (m_isSubmitted && m_readback.IsReady())
    {
        m_isSubmitted = false;
        Write();
    }
}

void FrameCapture::Write()
{
    const rhi::TextureSubresourceLayout& layout = m_readback.GetLayout();
    std::vector<std::byte> texels(static_cast<std::size_t>(layout.GetByteSize()));
    if (!m_readback.Read(texels))
    {
        return;
    }
    const bool isBgra = m_format == nvrhi::Format::BGRA8_UNORM || m_format == nvrhi::Format::SBGRA8_UNORM;
    const std::size_t width = layout.rowBytes / 4;
    const std::string header = std::format("P6\n{} {}\n255\n", width, layout.rowCount);
    std::vector<std::byte> file(header.size() + width * layout.rowCount * 3);
    std::memcpy(file.data(), header.data(), header.size());
    std::byte* target = file.data() + header.size();
    for (std::size_t i = 0; i < width * layout.rowCount; ++i)
    {
        const std::byte* const texel = texels.data() + i * 4;
        *target++ = texel[isBgra ? 2 : 0];
        *target++ = texel[1];
        *target++ = texel[isBgra ? 0 : 2];
    }
    if (core::FileSystem::WriteBinary(m_file, file))
    {
        REALITY_LOG(LogSandbox, Info, "Frame {} saved to {}", m_captureFrame, CVarFile.Get());
    }
    else
    {
        REALITY_LOG(LogSandbox, Error, "Cannot write the capture to {}", CVarFile.Get());
    }
}

} // namespace reality::sandbox
