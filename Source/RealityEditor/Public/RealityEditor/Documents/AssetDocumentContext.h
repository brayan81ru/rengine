#pragma once

#include <functional>
#include <string>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
class MaterialShaderRegistry;
}

namespace reality::editorui
{
class DialogManager;
class ToastManager;
}

namespace reality::engine
{
class ImGuiImages;
}

namespace reality::editor
{

class AssetCatalog;
class AssetPicker;
class InspectorRegistry;
class SceneSession;

// What the editors of assets may use. Everything is of the application and outlives the documents.
struct AssetDocumentContext
{
    const AssetCatalog& m_catalog;
    AssetPicker& m_picker;
    const InspectorRegistry& m_inspectors;
    const core::MaterialShaderRegistry& m_shaders; // Frozen, the same as the one of the renderer.
    SceneSession& m_session; // Its SceneExtractor has the assets that are drawn.
    engine::ImGuiImages& m_images;
    core::InputSystem& m_input;
    core::CVarRegistry& m_cvars;
    editorui::DialogManager& m_dialogs;
    editorui::ToastManager& m_toasts;

    std::function<void()> m_cook{}; // Cooks what has been saved. Empty: there is no cooker.
    // Writes the materials of a model of the project (its path in it) as assets, and cooks. Empty: there is no cooker.
    std::function<void(const std::string& model)> m_extractMaterials{};
    std::function<void(const std::string& path)> m_reveal{}; // Selects an asset in the browser.
    std::function<void(const std::string& path)> m_open{}; // Opens the document of another asset.
};

} // namespace reality::editor
