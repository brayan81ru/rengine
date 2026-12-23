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
        "  3D scene / 2D view    Tab             |               | press right stick",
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
        "  Outline next object   O               |               | d-pad right",
        "  Night / day           N               |               | d-pad up",
        "2D view:",
        "  Background hue        Left/Right      | right drag X  | left stick X",
        "  Background brightness Up/Down         | right drag Y  | left stick Y",
        "  Move image            W A S D         | left drag     | right stick",
        "  Scale image           Z / X           | wheel         | left / right trigger",
        "  Select texture        Q / E           | click on it   | LB / RB, d-pad left/right",
        "  Reset                 R               |               | A (south)",
    };
    for (const std::string_view line : kLines)
    {
        REALITY_LOG(LogSandbox, Info, "{}", line);
    }
}

} // namespace reality::sandbox
