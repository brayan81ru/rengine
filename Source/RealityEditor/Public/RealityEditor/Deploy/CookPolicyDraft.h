#pragma once

#include <RealityAssetMeta/CookPolicy.h>

#include <string>
#include <vector>

namespace reality::editor
{

// A CookPolicy that is being edited. See CookPolicyDocument.
struct CookPolicyDraft
{
    assetmeta::CookPolicy m_policy{};

    // Parallel to m_policy.m_profiles: the name that each one has in the file, to know which one was renamed. Empty: new.
    std::vector<std::string> m_savedNames{};

    friend bool operator==(const CookPolicyDraft&, const CookPolicyDraft&) = default;
};

} // namespace reality::editor
