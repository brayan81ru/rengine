#include <RealityEditor/UI/EditorImGuiCustomization.h>

#include "EditorLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityEditorUI/Theme/EditorSkins.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <string>

namespace reality::editor
{
namespace
{

core::CVar<std::string> CVarSkin("sys.Editor.Skin", std::string(editorui::GetEditorSkins().front().name),
                                 "Skin of the editor: the name of one of its skins.");

} // namespace

EditorImGuiCustomization::EditorImGuiCustomization(editorui::EditorTheme& theme) noexcept
    : m_theme(theme)
{
}

void EditorImGuiCustomization::Setup(ImGuiIO& io)
{
    m_theme.GetFonts().AddTo(*io.Fonts);
    // Panels float only inside the window: the viewports of Dear ImGui stay off.
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigDragClickToInputText = true;

    // A string CVar locks and copies when read, so it is read only when it changes, not every frame.
    m_skinSubscription = core::CVarRegistry::Get().Subscribe(CVarSkin, [this](const core::ICVar&) {
        m_isSkinChanged = true;
    });
    m_isSkinChanged = true;
    ReadSkin();
}

bool EditorImGuiCustomization::IsStyleOutdated()
{
    ReadSkin();
    return m_theme.IsStyleOutdated();
}

void EditorImGuiCustomization::ApplyStyle(ImGuiStyle& style, float scale)
{
    m_theme.ApplyStyle(style, scale);
}

void EditorImGuiCustomization::ReadSkin()
{
    if (!m_isSkinChanged)
    {
        return;
    }
    m_isSkinChanged = false;
    const std::string name = CVarSkin.Get();
    if (!m_theme.SetSkin(name) && !m_isUnknownSkinLogged)
    {
        m_isUnknownSkinLogged = true;
        REALITY_LOG(LogEditor, Warning, "There is no skin named '{}': sys.Editor.Skin is ignored", name);
    }
}

} // namespace reality::editor
