#include "ControlsHelp.h"

#include "SandboxLog.h"

#include <RealityCore/Log/Log.h>

#include <string_view>

namespace reality::sandbox
{

void ControlsHelp::Log()
{
    static constexpr std::string_view kLines[] = {
        "Controls (keyboard | mouse | gamepad):",
        "  Fullscreen            F11, Alt+Enter  |               | Y (north)",
        "  VSync off/on/mailbox  V               |               | X (west)",
        "  Show this list        F1              |               | Back",
        "  Quit                  Escape          | close window  | Start",
        "  Console               key above Tab   |               |",
        "  Statistics            F3              | its button    |",
        "3D scene:",
        "  Look                                  | right drag    | right stick",
        "  Move                  W A S D         | (right held)  | left stick",
        "  Down / up             Q / E           | (right held)  | left / right trigger",
        "  Faster                Left Shift      | (right held)  | LB",
        "  Reset the camera      R               |               | A (south)",
        "  Debug view            F2              |               | B (east)",
        "  Shadow filter         F4              |               |",
        "  Outline next object   O               |               | d-pad right",
        "  Night / day           N               |               | d-pad up",
        "  Flashlight            F               |               |",
        "  Move the Sun          arrows          |               |",
    };
    for (const std::string_view line : kLines)
    {
        REALITY_LOG(LogSandbox, Info, "{}", line);
    }
}

} // namespace reality::sandbox
