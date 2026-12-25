#include <RealityEditor/Assets/AssetDrag.h>

#include <RealityEditor/Assets/AssetCardDrawing.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Thumbnails/AssetThumbnails.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <cstdio>

namespace reality::editor
{
namespace
{

// What the target under the cursor said in this frame. Game Thread.
struct Verdict
{
    char text[160] = {};
    bool isRejected = false;
    int frame = -1;
};

Verdict s_verdict{};

void Say(const char* text, bool isRejected) noexcept
{
    std::snprintf(s_verdict.text, sizeof(s_verdict.text), "%s", text);
    s_verdict.isRejected = isRejected;
    s_verdict.frame = ImGui::GetFrameCount();
}

void Mark(const ImVec4& color, bool isOverImage)
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList& drawList = isOverImage ? *ImGui::GetForegroundDrawList() : *ImGui::GetWindowDrawList();
    if (!isOverImage)
    {
        drawList.AddRectFilled(min, max, ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, 0.18f)),
                               ImGui::GetStyle().FrameRounding);
    }
    drawList.AddRect(min, max, ImGui::ColorConvertFloat4ToU32(color), ImGui::GetStyle().FrameRounding, 0,
                     2.0f * scale);
}

} // namespace

const AssetDragPayload* AssetDrag::Get() noexcept
{
    const ImGuiPayload* const dragged = ImGui::GetDragDropPayload();
    return dragged != nullptr && dragged->IsDataType(AssetDragPayload::kName)
        ? static_cast<const AssetDragPayload*>(dragged->Data)
        : nullptr;
}

bool AssetDrag::Accept(const char* hint, bool isOverImage, const char* payload)
{
    Say(hint, false);
    Mark(editorui::EditorTheme::Get().GetPalette().accentHovered, isOverImage);
    return ImGui::AcceptDragDropPayload(payload != nullptr ? payload : AssetDragPayload::kName,
                                        ImGuiDragDropFlags_AcceptNoDrawDefaultRect)
        != nullptr;
}

void AssetDrag::Reject(const char* reason, bool isOverImage)
{
    Say(reason, true);
    Mark(editorui::EditorTheme::Get().GetPalette().error, isOverImage);
}

void AssetDrag::DrawPreview(const AssetCatalog& catalog, AssetThumbnails* thumbnails)
{
    const ImGuiPayload* const dragged = ImGui::GetDragDropPayload();
    const AssetDragPayload* const asset = Get();
    const bool isFolder = dragged != nullptr && dragged->IsDataType(kFolderPayload);
    if (asset == nullptr && !isFolder)
    {
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const bool hasVerdict = s_verdict.frame == ImGui::GetFrameCount();
    if (hasVerdict && s_verdict.isRejected)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_NotAllowed);
    }
    if (!ImGui::BeginTooltip())
    {
        return;
    }
    const float side = ImGui::GetTextLineHeight() * 2.5f;
    const AssetCatalogEntry* const entry = asset != nullptr ? catalog.Find(asset->m_id) : nullptr;
    const core::AssetType type = asset != nullptr ? asset->m_type : core::AssetType::Unknown;
    AssetCardDrawing::DrawImage(
        *ImGui::GetWindowDrawList(),
        entry != nullptr && thumbnails != nullptr ? thumbnails->Get(*entry) : ThumbnailView{},
        isFolder ? editorui::Icon::Folder : AssetPresentation::GetIcon(type),
        ImGui::GetColorU32(isFolder ? palette.textMuted : AssetPresentation::GetColor(type)),
        ImGui::GetCursorScreenPos(), side);
    ImGui::Dummy(ImVec2(side, side));
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted(isFolder        ? static_cast<const char*>(dragged->Data)
                           : entry != nullptr ? entry->m_name.c_str()
                                              : "Asset");
    if (asset != nullptr && asset->m_count > 1)
    {
        ImGui::TextDisabled("%s and %u more", AssetPresentation::GetTypeName(type), asset->m_count - 1);
    }
    else
    {
        ImGui::TextDisabled("%s", isFolder ? "Folder" : AssetPresentation::GetTypeName(type));
    }
    ImGui::EndGroup();
    if (hasVerdict)
    {
        ImGui::TextColored(s_verdict.isRejected ? palette.error : palette.accentHovered, "%s%s",
                           s_verdict.isRejected ? "Not allowed: " : "", s_verdict.text);
    }
    ImGui::EndTooltip();
}

} // namespace reality::editor
