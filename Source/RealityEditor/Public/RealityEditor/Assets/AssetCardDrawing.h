#pragma once

#include <RealityEditorUI/Icons/Icon.h>

#include <imgui.h>

#include <string_view>

namespace reality::editor
{

// The card of the grid of the browser, over an item of AssetCardDrawing::GetSize that was just submitted. That of the
// content browser of the previous editor of the author (C) Brayan Rivas. It does not allocate.
//
// Stateless. Threads: the Game Thread, during a frame of Dear ImGui.
class AssetCardDrawing
{
public:
    struct Card
    {
        std::string_view name{};
        const char* typeName = ""; // Under the name, if it fits in one line.
        editorui::Icon icon = editorui::Icon::File;
        ImVec4 color{}; // Of the type.
        bool isFolder = false;
        bool isSelected = false;
    };

    AssetCardDrawing() = delete;

    static ImVec2 GetSize(float tile) noexcept;
    static void Draw(const Card& card, float tile);
};

} // namespace reality::editor
