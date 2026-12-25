#pragma once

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

protected:
    IApplicationClient() = default;
};

} // namespace reality::engine
