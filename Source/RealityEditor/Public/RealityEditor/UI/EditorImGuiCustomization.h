#pragma once

#include <RealityCore/CVar/CVarSubscription.h>
#include <RealityEngine/ImGui/IImGuiCustomization.h>

namespace reality::editorui
{
class EditorTheme;
}

namespace reality::editor
{

// Gives the look of an EditorTheme to the ImGuiSession of the editor, because RealityEditorUI does not know RealityEngine.
//
//   editorui::EditorTheme theme;
//   EditorImGuiCustomization customization(theme);
//   auto imgui = engine::ImGuiSession::Create(source, clipboard, {&customization, &windowSystem.GetCursor()});
//
// Setup adds the fonts, and enables docking and typing in a number with a click. Panels may float, but only inside the
// window of the editor.
//
// CVars:
// - sys.Editor.Skin: the name of one of GetEditorSkins. Defaults to the first one. Read by Setup, and by IsStyleOutdated
//   after CVarRegistry::DispatchChanges has told of a change, so it is seen in the next frame of an application that
//   dispatches every frame; a name that does not exist keeps the current skin, and is logged once.
//
// Ownership: the application. The theme must outlive it. Threads: the Game Thread.
class EditorImGuiCustomization final : public engine::IImGuiCustomization
{
public:
    explicit EditorImGuiCustomization(editorui::EditorTheme& theme) noexcept;

    void Setup(ImGuiIO& io) override;
    bool IsStyleOutdated() override;
    void ApplyStyle(ImGuiStyle& style, float scale) override;

private:
    void ReadSkin();

    editorui::EditorTheme& m_theme;
    core::CVarSubscription m_skinSubscription;
    bool m_isSkinChanged = false;
    bool m_isUnknownSkinLogged = false;
};

} // namespace reality::editor
