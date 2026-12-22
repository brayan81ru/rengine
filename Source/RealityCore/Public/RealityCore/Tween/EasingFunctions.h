#pragma once

#include <RealityCore/Tween/Easing.h>

namespace reality::core
{

// The equations of Robert Penner. Implement them from their mathematical definition, without copying code.
// Source: http://robertpenner.com/easing/, with the constants of https://easings.net/.
//
// Sine, Expo and Elastic use functions of the standard library whose last bits depend on the platform: do not use
// them for cooked data. The others give the same bits everywhere.
class EasingFunctions
{
public:
    EasingFunctions() = delete;

    // time is clamped to [0, 1], and NaN counts as 0. Exactly 0 at 0 and 1 at 1, in all of them.
    // An unknown easing counts as Linear. In double, because it may move world positions. Safe from any thread.
    static double Evaluate(Easing easing, double time) noexcept;
};

} // namespace reality::core
