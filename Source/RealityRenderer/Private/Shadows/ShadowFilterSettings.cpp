#include "Shadows/ShadowFilterSettings.h"

namespace reality::renderer
{

ShadowFilterSettings ShadowFilterSettings::FromCVars()
{
    ShadowFilterSettings settings;
    settings.filter = ShadowFilter::Hard;
    return settings;
}

} // namespace reality::renderer
