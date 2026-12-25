#pragma once

#include <RealityEngine/Application/IFrameCapture.h>
#include <RealityRHI/Resources/TextureReadback.h>

#include <atomic>
#include <cstdint>
#include <filesystem>

namespace reality::rhi
{
class Device;
}

namespace reality::editorapp
{

// Saves one frame of the whole window, with its interface, to a PNG: see editor::PngEncoder.
//
// Lifetime: the Device must outlive it.
// Threads: the one that records the frame, except GetStatus, from any.
class WindowScreenshot final : public engine::IFrameCapture
{
public:
    enum class Status : std::uint8_t
    {
        None,
        Pending,
        Written,
        Failed, // With the reason logged.
    };

    // file: empty to never capture.
    WindowScreenshot(rhi::Device& device, std::filesystem::path file);

    // The frame whose engine::FrameProxy::m_tag is not zero, once.
    engine::FrameCaptureSource SelectSource(const engine::FrameProxy& proxy) override;
    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture) override;
    void MarkSubmitted() override;
    void Poll() override; // Writes the file when the copy has finished.

    Status GetStatus() const noexcept { return m_status.load(); }

private:
    void Write();

    rhi::TextureReadback m_readback;
    std::filesystem::path m_file;
    nvrhi::Format m_format = nvrhi::Format::UNKNOWN;
    std::atomic<Status> m_status{Status::None};
    bool m_isSubmitted = false;
};

} // namespace reality::editorapp
