#include "WidgetDriver.h"

#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/ContextMenu.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/Section.h>

using namespace reality::editorui;

TEST_CASE_FIXTURE(WidgetDriver, "Buttons report a click once")
{
    int presses = 0;
    for (int kind = 0; kind < 3; ++kind)
    {
        CAPTURE(kind);
        Show([&presses, kind] {
            presses += kind == 0   ? Button("Button", ButtonStyle::Danger)
                       : kind == 1 ? IconButton("##icon", Icon::Plus, "Add")
                                   : IconTextButton("##text", Icon::Save, "Save");
            return EditResult{};
        });
        const int before = presses;
        Click(Center());
        CHECK(presses == before + 1);
    }
}

TEST_CASE_FIXTURE(WidgetDriver, "A section folds and unfolds when its header is clicked")
{
    bool isOpen = false;
    Show([&] {
        isOpen = SectionHeader("Transform", Icon::Cube);
        return EditResult{};
    });
    CHECK(isOpen);
    Click(Center());
    CHECK_FALSE(isOpen);
    Click(Center());
    CHECK(isOpen);
}

TEST_CASE_FIXTURE(WidgetDriver, "The context menu opens with the right button, and its entries are chosen")
{
    int chosen = 0;
    bool isVisible = false;
    Show([&] {
        Button("Target");
        const ImVec2 itemMin = ImGui::GetItemRectMin();
        const ImVec2 itemMax = ImGui::GetItemRectMax();
        if (const ContextMenu menu("##Menu"); menu.IsOpen())
        {
            chosen += MenuItem("Delete", Icon::Trash, "Del");
            chosen += ToggleMenuItem("Visible", isVisible);
        }
        // The item that the driver reads is the button, not the last entry.
        ImGui::SetCursorScreenPos(itemMin);
        ImGui::Dummy(ImVec2(itemMax.x - itemMin.x, itemMax.y - itemMin.y));
        return EditResult{};
    });

    const auto choose = [this](int row) {
        MoveMouse(Center());
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, true);
        Step();
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, false);
        Steps();
        const ImGuiWindow* const popup = FindPopup("##Popup");
        REQUIRE(popup != nullptr);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float height = 15.0f; // The text of the body.
        Click(ImVec2(popup->Pos.x + 50.0f, popup->Pos.y + style.WindowPadding.y
                                               + (height + style.ItemSpacing.y) * static_cast<float>(row)
                                               + height * 0.5f));
    };
    choose(0);
    CHECK(chosen == 1);
    CHECK_FALSE(isVisible);
    choose(1);
    CHECK(chosen == 2);
    CHECK(isVisible);
}
