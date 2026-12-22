#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookRequest.h>
#include <Cook/CookSettings.h>

namespace reality::cooker
{

// Cooks a whole directory. Everything is cooked in memory first: if anything fails, nothing is written.
// The manifest is written last and lists the assets of this run only; older files are left alone.
class Cooker
{
public:
    static bool Run(const CookRequest& request, const CookSettings& settings, CookReport& report);
};

} // namespace reality::cooker
