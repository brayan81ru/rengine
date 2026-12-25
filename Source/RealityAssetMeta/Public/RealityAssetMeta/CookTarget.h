#pragma once

#include <RealityAssetMeta/CookPlatform.h>

#include <optional>
#include <string>

namespace reality::assetmeta
{

// For what a run cooks. Without anything, only the layers that are common to all: it never depends on the machine that
// cooks, whose output must be the same everywhere.
struct CookTarget
{
    std::optional<CookPlatform> m_platform{}; // The one of the profile, if there is a profile (CookPolicy::MakeTarget).
    std::string m_profile{}; // Name of a CookProfile. Empty: none.

    friend bool operator==(const CookTarget&, const CookTarget&) = default;
};

} // namespace reality::assetmeta
