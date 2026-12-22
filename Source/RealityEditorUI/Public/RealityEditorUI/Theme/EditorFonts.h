#pragma once

#include <RealityEditorUI/Theme/FontRole.h>

#include <array>
#include <cstddef>

struct ImFont;
struct ImFontAtlas;

namespace reality::editorui
{

// The fonts of the editor: Roboto for the text and Phosphor for the icons, embedded in the executable. Nothing is read
// from disk. Glyphs are rasterized as they are used and at the size in which they are drawn, so changing the scale does
// not load them again.
//
// Phosphor is a font apart, not merged with Roboto: DrawIcon centers each icon by what it draws, which text cannot do.
//
// Ownership: EditorTheme. The ImFont belong to the atlas, that is, to the context of Dear ImGui.
// Lifetime: the pointers are valid until that context is destroyed. AddTo again then, for another one.
// Threads: the Game Thread.
class EditorFonts
{
public:
    // Once per atlas, before its first frame. The atlas must not have fonts yet: the first one is the default.
    void AddTo(ImFontAtlas& atlas);

    // nullptr before AddTo, as in tests that do not need them: Dear ImGui then keeps its current font.
    ImFont* GetFont(FontRole role) const noexcept;
    ImFont* GetIconFont() const noexcept { return m_iconFont; }

private:
    std::array<ImFont*, static_cast<std::size_t>(FontRole::Count)> m_fonts{};
    ImFont* m_iconFont = nullptr;
};

} // namespace reality::editorui
