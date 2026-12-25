#pragma once

#include <functional>
#include <string>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::rhi
{
struct DeviceCaps;
}

namespace reality::editorui
{
class DialogManager;
class ToastManager;
}

namespace reality::editor
{

class AssetCatalog;
class AssetPicker;
class EditorProject;
class InspectorRegistry;

// What a ProjectSettingsPanel uses. All of it must outlive the panel.
struct ProjectSettingsPanelDesc
{
    EditorProject& project;
    core::CVarRegistry& cvars;
    const InspectorRegistry& registry;
    editorui::DialogManager& dialogs;
    editorui::ToastManager& toasts;

    // Both null without a catalog: the startup scene is then written as text.
    const AssetCatalog* catalog = nullptr;
    AssetPicker* picker = nullptr;

    // To say what this machine lacks in "Rendering". Null without a device.
    const rhi::DeviceCaps* caps = nullptr;

    // The logical path of identity of the scene that is open, for "Set as Start Scene". Empty result: it has not been saved
    // in the project, and the button is disabled. May be null.
    std::function<std::string()> getOpenScene{};
};

} // namespace reality::editor
