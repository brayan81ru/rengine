#include "AssetSizeLimit.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::core
{
namespace
{

CVar<std::int32_t> CVarMaxFileSize("sys.Assets.MaxFileSize", 1024,
                                   "Largest asset file that is loaded, in MiB. At least 1.");

} // namespace

std::uint64_t AssetSizeLimit::GetBytes() noexcept
{
    return static_cast<std::uint64_t>(std::max<std::int32_t>(CVarMaxFileSize.Get(), 1)) * 1024 * 1024;
}

} // namespace reality::core
