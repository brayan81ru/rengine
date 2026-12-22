#pragma once

#include <Cook/CookSettings.h>

namespace reality::cooker
{

// The sys.Cooker.* CVars.
class CookSettingsCVars
{
public:
    // Current values, clamped to the supported ranges.
    static CookSettings Read();
};

} // namespace reality::cooker
