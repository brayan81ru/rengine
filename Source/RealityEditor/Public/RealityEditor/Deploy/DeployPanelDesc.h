#pragma once

#include <functional>
#include <string>

namespace reality::core
{
class ThreadPool;
}

namespace reality::editorui
{
class DialogManager;
class ToastManager;
}

namespace reality::editor
{

class EditorProject;
class InspectorRegistry;

// What a DeployPanel uses. All of it must outlive the panel.
struct DeployPanelDesc
{
    EditorProject& project;
    const InspectorRegistry& registry;
    core::ThreadPool& workers;
    editorui::DialogManager& dialogs;
    editorui::ToastManager& toasts;

    std::string editorPlatform{}; // "windows", "linux" or "macos".
    bool canCook = false; // false: without AssetCooker, or read only. The profiles are shown, but no target can be chosen.

    // After Assets.rcook has been written: to cook again, and for whoever has a copy of the policy, such as AssetInspector.
    std::function<void()> onApplied{};
};

} // namespace reality::editor
