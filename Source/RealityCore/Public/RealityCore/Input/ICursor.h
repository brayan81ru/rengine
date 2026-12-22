#pragma once

#include <RealityCore/Input/CursorShape.h>

namespace reality::core
{

// The shape of the cursor of the mouse, over all the windows of the application. The window system implements it; tests
// record it. Whether it is visible is another matter: InputSystem::SetCursorMode.
//
// Threads: the one that owns the window system (the Game Thread, which is the main one).
class ICursor
{
public:
    virtual ~ICursor() = default;

    // Kept until the next call, also through the changes of mode. A shape that the system does not have is an Arrow.
    // Cheap if it is already the current one, so it may be called every frame.
    virtual void SetShape(CursorShape shape) = 0;
};

} // namespace reality::core
