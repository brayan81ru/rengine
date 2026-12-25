#pragma once

#include <RealityCore/Formats/AssetType.h>
#include <RealityEditorUI/Icons/Icon.h>

#include <imgui.h>

#include <string_view>

namespace reality::editor
{

// How each type of asset is called and drawn, the same in the browser and in the asset fields.
//
// Stateless. Threads: the Game Thread.
class AssetPresentation
{
public:
    AssetPresentation() = delete;

    static const char* GetTypeName(core::AssetType type) noexcept;
    static editorui::Icon GetIcon(core::AssetType type) noexcept;
    static ImVec4 GetColor(core::AssetType type) noexcept; // Of the EditorTheme.

    // The one of the metadata "AssetType" of a property: "Mesh", "Texture"... Unknown for anything else.
    static core::AssetType FindType(std::string_view name) noexcept;
};

} // namespace reality::editor
