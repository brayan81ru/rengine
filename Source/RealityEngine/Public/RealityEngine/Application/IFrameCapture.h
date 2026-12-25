#pragma once

#include <RealityEngine/Application/FrameCaptureSource.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::engine
{

struct FrameProxy;

// Whoever wants to read frames back: ImageCapture, and the screenshot of the editor. FrameRenderer calls it, in this order
// for each frame: Poll, SelectSource, AddPass unless it was None, MarkSubmitted.
//
// Ownership: whoever adds it to ApplicationHost, and it must outlive its Run.
// Threads: the Render Thread; the last Poll, on the Game Thread with the GPU and the Render Thread idle.
class IFrameCapture
{
public:
    virtual ~IFrameCapture() = default;

    IFrameCapture(const IFrameCapture&) = delete;
    IFrameCapture& operator=(const IFrameCapture&) = delete;

    virtual void Poll() = 0; // Takes a copy that has finished. Cheap when there is nothing to do.

    // Only for the frames that are drawn. Scene without an image of the scene in the frame counts as None.
    virtual FrameCaptureSource SelectSource(const FrameProxy& proxy) = 0;

    // Declares the copy to the CPU of texture, of 8 bits per channel and four channels (RGBA or BGRA).
    virtual void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture) = 0;

    virtual void MarkSubmitted() = 0; // The command list of the graph has been executed.

protected:
    IFrameCapture() = default;
};

} // namespace reality::engine
