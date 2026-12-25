#pragma once

#include <RealityEngine/Application/IFrameCapture.h>
#include <RealityRHI/Resources/TextureReadback.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <filesystem>

namespace reality::rhi
{
class Device;
}

namespace reality::engine
{

// Saves the image of the scene of one frame to a file, to check it in unattended runs and to compare the game with the editor.
//
// CVars, read once:
// - sys.Capture.File: a .ppm (binary P6) to write. Empty: no capture.
// - sys.Capture.Frame: number of the frame that is captured, starting at 1. Only frames whose scene has a camera and an
//   environment count, so that a loading screen is not captured. Defaults to 1.
//
// Lifetime: the Device must outlive it. Threads: see IFrameCapture.
class ImageCapture final : public IFrameCapture
{
public:
    explicit ImageCapture(rhi::Device& device);

    void Poll() override;
    FrameCaptureSource SelectSource(const FrameProxy& proxy) override;
    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture) override;
    void MarkSubmitted() override;

private:
    void Write();

    rhi::TextureReadback m_readback;
    std::filesystem::path m_file;
    nvrhi::Format m_format = nvrhi::Format::UNKNOWN;
    std::uint64_t m_frame = 0;
    std::uint64_t m_captureFrame = 0;
    bool m_isRecorded = false;
    bool m_isSubmitted = false;
};

} // namespace reality::engine
