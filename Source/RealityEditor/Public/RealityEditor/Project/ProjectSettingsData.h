#pragma once

#include <RealityCore/CVar/CVarValue.h>
#include <RealityEngine/Transform/LayerMask.h>

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reality::editor
{

// What the panel Project edits. See ProjectSettingsDocument.
struct ProjectSettingsData
{
    std::string m_name{}; // ProjectDescriptor::m_name.
    std::array<std::string, engine::LayerMask::kLayerCount> m_layers{}; // By number. Empty: without name.
    std::vector<std::string> m_tags{}; // Sorted, without repeated ones.

    // The Project layer, by the name of the CVar. Only the registered ones with a valid value: the others stay in the file as
    // they are.
    std::map<std::string, core::CVarValue, std::less<>> m_cvars{};

    friend bool operator==(const ProjectSettingsData&, const ProjectSettingsData&) = default;
};

} // namespace reality::editor
