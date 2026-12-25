#pragma once

#include <filesystem>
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
class GameExport;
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

    // The section "Export". gameExport: null if the editor cannot export, without AssetCooker or read only.
    const GameExport* gameExport = nullptr;
    std::function<bool()> isCooking{}; // Export waits while the queue of the cooker is busy.
    // output: empty for Builds/<profile>. The application offers to save and to apply first, and reports the result.
    std::function<void(const std::string& profile, const std::filesystem::path& output)> onExport{};
    std::function<void(const std::string& profile)> onExportTo{}; // Asks for the folder, then as onExport.
    std::function<void()> onCancelExport{};
    std::function<void(const std::filesystem::path& executable)> onRunGame{};
};

} // namespace reality::editor
