#include "WindowScreenshot.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogCategoryMacros.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Screenshot/PngEncoder.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include "EditorLog.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace reality::editorapp
{

WindowScreenshot::WindowScreenshot(rhi::Device& device, std::filesystem::path file)
    : m_readback(device, "Editor screenshot")
    , m_file(std::move(file))
{
}

engine::FrameCaptureSource WindowScreenshot::SelectSource(const engine::FrameProxy& proxy)
{
    return proxy.m_tag != 0 && !m_file.empty() && m_status.load() == Status::None ? engine::FrameCaptureSource::Window
                                                                                   : engine::FrameCaptureSource::None;
}

void WindowScreenshot::AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture)
{
    if (m_file.empty() || m_status.load() != Status::None)
    {
        return;
    }
    m_status.store(Status::Pending);
    rendercore::RdgPassBuilder pass = graph.AddPass("Screenshot", rendercore::RdgPassKind::Copy);
    pass.Flags(rendercore::RdgPassFlags::NeverCull);
    pass.Read(texture, rendercore::RdgAccess::CopyRead);
    pass.Execute([this, texture](const rendercore::RdgPassContext& context) {
        nvrhi::ITexture& source = context.GetTexture(texture);
        m_format = source.getDesc().format;
        if (m_readback.Record(context.GetCommandList(), source))
        {
            m_isSubmitted = false;
        }
        else
        {
            m_status.store(Status::Failed);
        }
    });
}

void WindowScreenshot::MarkSubmitted()
{
    if (m_status.load() == Status::Pending && !m_isSubmitted)
    {
        m_readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        m_isSubmitted = true;
    }
}

void WindowScreenshot::Poll()
{
    if (m_status.load() == Status::Pending && m_isSubmitted && m_readback.IsReady())
    {
        Write();
    }
}

void WindowScreenshot::Write()
{
    const rhi::TextureSubresourceLayout& layout = m_readback.GetLayout();
    std::vector<std::byte> texels(static_cast<std::size_t>(layout.GetByteSize()));
    const std::string name = core::Paths::ToUtf8(m_file).value_or("?");
    const bool isBgra = m_format == nvrhi::Format::BGRA8_UNORM || m_format == nvrhi::Format::SBGRA8_UNORM;
    const bool isRgba = m_format == nvrhi::Format::RGBA8_UNORM || m_format == nvrhi::Format::SRGBA8_UNORM;
    if ((!isBgra && !isRgba) || !m_readback.Read(texels))
    {
        REALITY_LOG(LogEditorApp, Error, "Cannot read the screenshot for {}", name);
        m_status.store(Status::Failed);
        return;
    }
    const std::size_t width = layout.rowBytes / 4;
    std::vector<std::byte> pixels(width * layout.rowCount * 3);
    for (std::size_t i = 0; i < width * layout.rowCount; ++i)
    {
        const std::byte* const texel = texels.data() + i * 4;
        pixels[i * 3] = texel[isBgra ? 2 : 0];
        pixels[i * 3 + 1] = texel[1];
        pixels[i * 3 + 2] = texel[isBgra ? 0 : 2];
    }
    const std::vector<std::byte> file = editor::PngEncoder::EncodeRgb(
        pixels, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(layout.rowCount));
    if ((m_file.has_parent_path() && !core::FileSystem::CreateDirectories(m_file.parent_path()))
        || !core::FileSystem::WriteBinary(m_file, file))
    {
        REALITY_LOG(LogEditorApp, Error, "Cannot write {}", name);
        m_status.store(Status::Failed);
        return;
    }
    REALITY_LOG(LogEditorApp, Info, "Screenshot saved to {}", name);
    m_status.store(Status::Written);
}

} // namespace reality::editorapp
