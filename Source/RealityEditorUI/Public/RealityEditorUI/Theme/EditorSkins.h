#pragma once

#include <RealityEditorUI/Theme/EditorSkin.h>

#include <span>

namespace reality::editorui
{

// The skins of the editor, which live as long as the process. Never empty; the first one is the default.
// - "Reality Dark": the look of the editor.
// - "Reality High Contrast".
//
// Threads: any.
std::span<const EditorSkin> GetEditorSkins() noexcept;

} // namespace reality::editorui
