#include <RealityEditor/Assets/AssetCardDrawing.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>

#include <algorithm>
#include <cfloat>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr float kStripe = 2.0f;
constexpr float kShadow = 3.0f;

// The rectangle of an image of that aspect, fitted in a square.
std::pair<ImVec2, ImVec2> Fit(const ImVec2& position, float side, float aspect) noexcept
{
    const float ratio = aspect > 0.0f ? aspect : 1.0f;
    const ImVec2 size = ratio >= 1.0f ? ImVec2(side, side / ratio) : ImVec2(side * ratio, side);
    const ImVec2 min(position.x + (side - size.x) * 0.5f, position.y + (side - size.y) * 0.5f);
    return {min, ImVec2(min.x + size.x, min.y + size.y)};
}

} // namespace

void AssetCardDrawing::DrawImage(ImDrawList& drawList, const ThumbnailView& thumbnail, editorui::Icon icon,
                                 ImU32 iconColor, const ImVec2& position, float side)
{
    if (thumbnail.m_image == renderer::ImGuiTextureId::Invalid)
    {
        editorui::DrawIcon(drawList, icon, position, side, iconColor);
        return;
    }
    const auto [min, max] = Fit(position, side, thumbnail.m_aspect);
    drawList.AddImage(static_cast<ImTextureID>(thumbnail.m_image), min, max);
}

ImVec2 AssetCardDrawing::GetSize(float tile) noexcept
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::FontScope font(editorui::FontRole::Small);
    return ImVec2(tile, tile + kStripe * theme.GetScale() + ImGui::GetTextLineHeight() * 2.0f
                            + theme.GetMetrics().innerSpacingX);
}

void AssetCardDrawing::Draw(const Card& card, float tile)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float rounding = theme.GetMetrics().frameRounding;
    const float padding = theme.GetMetrics().innerSpacingX;
    const float stripe = kStripe * theme.GetScale();
    const bool isHovered = ImGui::IsItemHovered();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const ImVec2 imageMax(max.x, min.y + tile);
    ImDrawList& drawList = *ImGui::GetWindowDrawList();

    if (card.isFolder)
    {
        // Folders are flat: a background only shows the hover and the selection.
        if (card.isSelected || isHovered)
        {
            drawList.AddRectFilled(min, max,
                                   ImGui::GetColorU32(card.isSelected ? palette.groupHeaderBg : palette.headerHovered),
                                   rounding);
        }
    }
    else
    {
        const float shadow = kShadow * theme.GetScale();
        drawList.AddRectFilled(ImVec2(min.x + shadow * 0.5f, min.y + shadow),
                               ImVec2(max.x + shadow * 0.5f, max.y + shadow),
                               ImGui::GetColorU32(ImVec4(palette.overlayShadow.x, palette.overlayShadow.y, palette.overlayShadow.z,
                                                         palette.overlayShadow.w * 0.4f)),
                               rounding);
        drawList.AddRectFilled(min, max,
                               ImGui::GetColorU32(isHovered ? palette.headerHovered : palette.groupHeaderBg), rounding);
        drawList.AddRectFilled(min, imageMax, ImGui::GetColorU32(palette.frameBg), rounding,
                               ImDrawFlags_RoundCornersTop);
        if (card.isSelected)
        {
            drawList.AddRectFilled(ImVec2(min.x, imageMax.y), max, ImGui::GetColorU32(palette.accent), rounding,
                                   ImDrawFlags_RoundCornersBottom);
        }
    }

    const float iconSize = tile * (card.isFolder ? 0.76f : 0.42f);
    // Folder icons sit low in the image, next to their name.
    const float drop = card.isFolder ? 0.8f : 0.5f;
    if (card.thumbnail.m_image != renderer::ImGuiTextureId::Invalid)
    {
        const auto [from, to] = Fit(min, tile, card.thumbnail.m_aspect);
        // Only an image that reaches the top corners is rounded with them.
        const bool isFull = to.x - from.x >= tile && to.y - from.y >= tile;
        drawList.AddImageRounded(static_cast<ImTextureID>(card.thumbnail.m_image), from, to, ImVec2(0.0f, 0.0f),
                                 ImVec2(1.0f, 1.0f), IM_COL32_WHITE, isFull ? rounding : 0.0f,
                                 ImDrawFlags_RoundCornersTop);
    }
    else
    {
        editorui::DrawIcon(drawList, card.icon,
                           ImVec2(min.x + (tile - iconSize) * 0.5f, min.y + (tile - iconSize) * drop), iconSize,
                           ImGui::GetColorU32(card.color));
    }
    if (!card.isFolder)
    {
        drawList.AddRectFilled(ImVec2(min.x, imageMax.y), ImVec2(max.x, imageMax.y + stripe),
                               ImGui::GetColorU32(card.color));
    }

    const editorui::FontScope font(editorui::FontRole::Small);
    ImFont* const face = ImGui::GetFont();
    const float size = ImGui::GetFontSize();
    const float line = ImGui::GetTextLineHeight();
    const float textWidth = max.x - min.x - padding * 2.0f;
    const ImVec4 clip(min.x + padding * 0.5f, min.y, max.x - padding * 0.5f, max.y);
    const ImU32 textColor = ImGui::GetColorU32(card.isSelected && !card.isFolder ? palette.textOnAccent : palette.text);
    const char* const begin = card.name.data();
    const char* const end = begin + card.name.size();
    const auto width = [face, size](const char* from, const char* to) {
        return face->CalcTextSizeA(size, FLT_MAX, 0.0f, from, to).x;
    };
    // Folder names are centered under their icon; cards read left to right.
    const auto write = [&](const char* from, const char* to, float y, ImU32 color) {
        const float x = card.isFolder ? min.x + std::max((max.x - min.x - width(from, to)) * 0.5f, 0.0f)
                                      : min.x + padding;
        drawList.AddText(face, size, ImVec2(x, y), color, from, to, 0.0f, &clip);
    };

    // Two lines at most, broken after a separator if there is one in the second half.
    const char* split = end;
    if (width(begin, end) > textWidth)
    {
        static_cast<void>(face->CalcTextSizeA(size, textWidth, 0.0f, begin, end, &split));
        split = std::max(split, begin + 1);
        for (const char* at = split; at > begin + (split - begin) / 2; --at)
        {
            if (at[-1] == '_' || at[-1] == '-' || at[-1] == '.' || at[-1] == ' ')
            {
                split = at;
                break;
            }
        }
        while (split < end && (static_cast<unsigned char>(*split) & 0xC0) == 0x80)
        {
            ++split;
        }
    }
    const float nameY = imageMax.y + stripe + padding * 0.5f;
    write(begin, split, nameY, textColor);
    if (split < end)
    {
        write(split, end, nameY + line, textColor);
    }
    else if (!card.isFolder)
    {
        const char* to = card.typeName;
        while (*to != '\0')
        {
            ++to;
        }
        write(card.typeName, to, nameY + line,
              ImGui::GetColorU32(card.isSelected ? palette.textOnAccent : palette.textMuted));
    }
    if (!card.isFolder)
    {
        drawList.AddRect(min, max, ImGui::GetColorU32(card.isSelected ? palette.accentHovered : palette.border),
                         rounding, 0, card.isSelected ? 2.0f : 1.0f);
    }
}

} // namespace reality::editor
