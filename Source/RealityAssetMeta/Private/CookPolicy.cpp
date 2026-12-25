#include <RealityAssetMeta/CookPolicy.h>

namespace reality::assetmeta
{

std::optional<CookTarget> CookPolicy::MakeTarget(std::string_view profile) const
{
    for (const CookProfile& candidate : m_profiles)
    {
        if (candidate.m_name == profile)
        {
            return CookTarget{candidate.m_platform, candidate.m_name};
        }
    }
    return std::nullopt;
}

} // namespace reality::assetmeta
