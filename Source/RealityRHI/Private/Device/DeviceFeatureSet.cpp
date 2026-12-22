#include <RealityRHI/Device/DeviceFeatureSet.h>

#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>

namespace reality::rhi
{

DeviceFeatureSet DeviceFeatureSet::Parse(std::string_view names)
{
    constexpr std::string_view kSpaces = " \t\r\n";

    DeviceFeatureSet set;
    while (!names.empty())
    {
        const std::size_t comma = names.find(',');
        std::string_view name = names.substr(0, comma);
        names.remove_prefix(comma == std::string_view::npos ? names.size() : comma + 1);

        const std::size_t first = name.find_first_not_of(kSpaces);
        if (first == std::string_view::npos)
        {
            continue;
        }
        name = name.substr(first, name.find_last_not_of(kSpaces) - first + 1);

        if (const std::optional<DeviceFeature> feature = ParseDeviceFeature(name))
        {
            set.Add(*feature);
        }
        else
        {
            REALITY_LOG(LogRHI, Warning, "Unknown device feature \"{}\"", name);
        }
    }
    return set;
}

} // namespace reality::rhi
