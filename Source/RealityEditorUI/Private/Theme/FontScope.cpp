#include <RealityEditorUI/Theme/FontScope.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

namespace reality::editorui
{

FontScope::FontScope(FontRole role)
{
    // Without fonts the pointer is null, which keeps the current one and only changes the size.
    ImGui::PushFont(EditorTheme::Get().GetFonts().GetFont(role), GetFontSize(role));
}

FontScope::~FontScope()
{
    ImGui::PopFont();
}

} // namespace reality::editorui
