#pragma once

#include <RealityEditorUI/Theme/EditorMetrics.h>
#include <RealityEditorUI/Theme/EditorPalette.h>

#include <string_view>

namespace reality::editorui
{

struct EditorSkin
{
    std::string_view name{}; // Unique. Saved in the settings of the user, and shown.
    EditorPalette palette{};
    EditorMetrics metrics{}; // Without scale.
};

} // namespace reality::editorui
