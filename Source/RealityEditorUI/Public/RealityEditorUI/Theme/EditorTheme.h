#pragma once

#include <RealityEditorUI/Theme/EditorFonts.h>
#include <RealityEditorUI/Theme/EditorMetrics.h>
#include <RealityEditorUI/Theme/EditorPalette.h>
#include <RealityEditorUI/Theme/MessageSeverity.h>

#include <string_view>

struct ImGuiStyle;

namespace reality::editorui
{

struct EditorSkin;

// The only source of colors, sizes and fonts of the editor.
//
//   EditorTheme theme;
//   theme.GetFonts().AddTo(*ImGui::GetIO().Fonts); // Once.
//   theme.ApplyStyle(ImGui::GetStyle(), scale); // At the start, and before a frame while IsStyleOutdated.
//
// In the editor, editor::EditorImGuiCustomization does both. The widgets find the theme with Get, as they find Dear ImGui
// itself, so that not every call has to carry it.
//
// Ownership: the application; at most one at a time (asserted). Tests create their own.
// Lifetime: it must outlive the frames that draw widgets. It may be created before the context of Dear ImGui and
// destroyed after it.
// Threads: the Game Thread.
class EditorTheme
{
public:
    // With the first skin of GetEditorSkins and without scale.
    EditorTheme();
    ~EditorTheme();

    EditorTheme(const EditorTheme&) = delete;
    EditorTheme& operator=(const EditorTheme&) = delete;

    // The one that exists (asserted).
    static const EditorTheme& Get() noexcept;

    // false, without changes, if no skin has that name. Between frames, because the metrics change at once.
    bool SetSkin(std::string_view name);
    const EditorSkin& GetSkin() const noexcept { return *m_skin; }

    const EditorPalette& GetPalette() const noexcept;
    const EditorMetrics& GetMetrics() const noexcept { return m_metrics; } // With the scale of ApplyStyle.
    float GetScale() const noexcept { return m_scale; }
    ImVec4 GetSeverityColor(MessageSeverity severity) const noexcept;

    EditorFonts& GetFonts() noexcept { return m_fonts; }
    const EditorFonts& GetFonts() const noexcept { return m_fonts; }

    // true from the construction and from each change of skin until ApplyStyle.
    bool IsStyleOutdated() const noexcept { return m_isStyleOutdated; }

    // Replaces all of style, scale included, and scales the metrics. scale: positive; the session has already limited it.
    // Between frames.
    void ApplyStyle(ImGuiStyle& style, float scale);

private:
    const EditorSkin* m_skin; // Never null.
    EditorMetrics m_metrics;
    EditorFonts m_fonts;
    float m_scale = 1.0f;
    bool m_isStyleOutdated = true;
};

} // namespace reality::editorui
