#pragma once

#include <RealityEngine/Application/LoadProgress.h>

namespace reality::engine
{

struct ApplicationFrame;
struct FrameProxy;

// What makes each application different: the game, the editor, the demo. ApplicationHost has everything else.
//
// Ownership: whoever calls ApplicationHost::Run. Threads: the Game Thread, which is the main one.
class IApplicationClient
{
public:
    virtual ~IApplicationClient() = default;

    IApplicationClient(const IApplicationClient&) = delete;
    IApplicationClient& operator=(const IApplicationClient&) = delete;

    // Reads the input, moves the world and replaces the whole of proxy, except m_framebufferSize, also when nothing will be
    // drawn: the changes of the assets are given only once.
    //
    // It calls CVarRegistry::DispatchChanges, once, where it wants the changes of the console to be seen.
    //
    // false to quit: that frame is not drawn, and proxy may be left half written.
    virtual bool Update(const ApplicationFrame& frame, FrameProxy& proxy) = 0;

    // What the client is still loading before its first frame can be shown, asked before Run does anything and after every
    // Update. While something is pending at the start, ApplicationHost keeps the startup screen and draws the frames of
    // the client out of sight. Nothing by default: the client is shown from its first frame.
    virtual LoadProgress GetLoadProgress() const { return {}; }

protected:
    IApplicationClient() = default;
};

} // namespace reality::engine
