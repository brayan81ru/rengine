#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookRequest.h>
#include <Cook/CookSettings.h>

#include <RealityCore/Material/MaterialShaderRegistry.h>

namespace reality::cooker
{

// Cooks a whole directory. Everything is cooked in memory first: if anything fails, nothing is written.
// The manifest is written last and lists the assets of this run only; older files are left alone.
class Cooker
{
public:
    // shaders: those that the .rmaterial and .rmatinst may name, frozen. nullptr: those of the engine.
    static bool Run(const CookRequest& request, const CookSettings& settings, CookReport& report,
                    const core::MaterialShaderRegistry* shaders = nullptr);
};

} // namespace reality::cooker
