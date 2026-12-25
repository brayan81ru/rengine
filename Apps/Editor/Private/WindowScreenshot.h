#pragma once

#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <atomic>
#include <cstdint>
#include <filesystem>

namespace reality::rendercore
{
class RenderGraph;
}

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
class WindowScreenshot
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

    // Declares the copy to the CPU of texture, of 8 bits per channel and four channels (RGBA or BGRA). Once.
    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture);

    // After the command list of the graph has been executed.
    void MarkSubmitted();

    // Once per frame, and with the GPU idle before closing: writes the file when the copy has finished.
    void Poll();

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
