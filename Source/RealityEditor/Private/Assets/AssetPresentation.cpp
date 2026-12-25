#include <RealityEditor/Assets/AssetPresentation.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <cstdint>

namespace reality::editor
{

const char* AssetPresentation::GetTypeName(core::AssetType type) noexcept
{
    switch (type)
    {
    case core::AssetType::Mesh: return "Mesh";
    case core::AssetType::Texture: return "Texture";
    case core::AssetType::Material: return "Material";
    case core::AssetType::Font: return "Font";
    case core::AssetType::Scene: return "Scene";
    case core::AssetType::Prefab: return "Prefab";
    case core::AssetType::Unknown: break;
    }
    return "Asset";
}

editorui::Icon AssetPresentation::GetIcon(core::AssetType type) noexcept
{
    using editorui::Icon;
    switch (type)
    {
    case core::AssetType::Mesh: return Icon::Mesh;
    case core::AssetType::Texture: return Icon::Texture;
    case core::AssetType::Material: return Icon::Material;
    case core::AssetType::Scene: return Icon::Scene;
    case core::AssetType::Prefab: return Icon::Prefab;
    case core::AssetType::Font:
    case core::AssetType::Unknown: break;
    }
    return Icon::File;
}

// The colors of the previous editor of the author (C) Brayan Rivas.
ImVec4 AssetPresentation::GetColor(core::AssetType type) noexcept
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    switch (type)
    {
    case core::AssetType::Material:
    case core::AssetType::Prefab: return palette.warning;
    case core::AssetType::Texture: return palette.accentHovered;
    case core::AssetType::Scene: return palette.accent;
    case core::AssetType::Font: return palette.success;
    case core::AssetType::Mesh:
    case core::AssetType::Unknown: break;
    }
    return palette.text;
}

core::AssetType AssetPresentation::FindType(std::string_view name) noexcept
{
    for (std::uint32_t i = 1; i <= static_cast<std::uint32_t>(core::AssetType::Prefab); ++i)
    {
        const auto type = static_cast<core::AssetType>(i);
        if (name == GetTypeName(type))
        {
            return type;
        }
    }
    return core::AssetType::Unknown;
}

} // namespace reality::editor
