#pragma once

#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <cstdint>
#include <filesystem>
#include <string>

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::sandbox
{

// Saves one frame to an image file, to check what the demo draws in unattended runs.
//
// CVars, read once:
// - sys.Sandbox.Capture.File: a .ppm (binary P6) to write. Empty: no capture.
// - sys.Sandbox.Capture.Frame: number of the drawn frame that is captured, starting at 1.
//
// Lifetime: the Device must outlive it.
// Threads: the one that records the frame.
class FrameCapture
{
public:
    explicit FrameCapture(rhi::Device& device);

    // Once per drawn frame. Whether this one has to be captured: then the caller draws it into a texture and
    // calls AddPass with it.
    bool BeginFrame() noexcept;

    // Declares the copy of texture, of 8 bits per channel and four channels, to the CPU.
    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture);

    // After the command list of the graph has been executed.
    void MarkSubmitted();

    // Writes the file once the copy has finished. Cheap when there is nothing to do.
    void Poll();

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

} // namespace reality::sandbox
