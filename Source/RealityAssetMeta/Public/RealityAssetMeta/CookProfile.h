#pragma once

#include <RealityAssetMeta/CookPlatform.h>

#include <string>

namespace reality::assetmeta
{

// A way of deploying the game: "Windows High", "Demo". Its settings are in CookPolicy and in each asset, by its name.
//
// Tickets 20.2 (compression, bundles, name of the key) and E.28 (output) add their options here when they implement them.
struct CookProfile
{
    std::string m_name{}; // Not empty, up to 64 characters of [A-Za-z0-9 _-]. Unique, ignoring the case.
    CookPlatform m_platform = CookPlatform::Windows;

    friend bool operator==(const CookProfile&, const CookProfile&) = default;
};

} // namespace reality::assetmeta
