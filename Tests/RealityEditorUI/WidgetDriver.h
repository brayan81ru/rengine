#pragma once

#include "EditorUiFixture.h"

#include <RealityEditorUI/Widgets/EditResult.h>

#include <imgui_internal.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Drives the widgets of one window with the mouse and the keyboard of Dear ImGui, and follows the rules of EditResult
// as a caller of a field does.
struct WidgetDriver : EditorUiFixture
{
    // What a caller of EditResult.h would have done with the events of all the frames.
    struct Caller
    {
        bool isOpen = false;
        int started = 0;
        int changed = 0;
        int finished = 0;
        int cancelled = 0;
        int startedAndFinishedInOneFrame = 0;
        std::uint8_t components = 0; // Of all the changes.

        void Process(const reality::editorui::EditResult& result)
        {
            CHECK_FALSE((result.changed && result.cancelled));
            CHECK_FALSE((result.finished && result.cancelled));
            CHECK((result.changedComponents != 0) == result.changed);
            started += result.started;
            changed += result.changed;
            finished += result.finished;
            cancelled += result.cancelled;
            components = static_cast<std::uint8_t>(components | result.changedComponents);
            startedAndFinishedInOneFrame += result.started && result.finished;

            const bool wasOpen = isOpen;
            if (isOpen)
            {
                if (result.finished || result.cancelled)
                {
                    isOpen = false;
                }
            }
            else
            {
                // Without an edit in progress there is nothing to change or end.
                CHECK((result.started || (!result.changed && !result.finished && !result.cancelled)));
            }
            if (result.started)
            {
                CHECK_FALSE(isOpen); // One at a time.
                isOpen = true;
                if (!wasOpen && (result.finished || result.cancelled))
                {
                    isOpen = false;
                }
            }
        }
    };

    Caller caller;
    std::function<reality::editorui::EditResult()> field;
    ImVec2 min{};
    ImVec2 max{};

    WidgetDriver()
    {
        // Longer than a double click.
        ImGui::GetIO().DeltaTime = 0.4f;
    }

    void Step()
    {
        Frame([this] {
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
            ImGui::SetNextWindowSize(ImVec2(900.0f, 700.0f));
            ImGui::Begin("Test", nullptr, ImGuiWindowFlags_NoSavedSettings);
            if (field)
            {
                ImGui::SetNextItemWidth(400.0f);
                const reality::editorui::EditResult result = field();
                min = ImGui::GetItemRectMin();
                max = ImGui::GetItemRectMax();
                caller.Process(result);
            }
            ImGui::End();
        });
    }

    void Steps(int count = 3)
    {
        for (int index = 0; index < count; ++index)
        {
            Step();
        }
    }

    // The field whose events are followed; two frames, so that Dear ImGui knows where it is.
    void Show(std::function<reality::editorui::EditResult()> draw)
    {
        field = std::move(draw);
        Steps(2);
    }

    void MoveMouse(ImVec2 position)
    {
        ImGui::GetIO().AddMousePosEvent(position.x, position.y);
        Step();
    }

    void MouseDown()
    {
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        Step();
    }

    void MouseUp()
    {
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        Step();
    }

    void Click(ImVec2 position)
    {
        MoveMouse(position);
        MouseDown();
        MouseUp();
        Step();
    }

    void Drag(ImVec2 from, ImVec2 to)
    {
        MoveMouse(from);
        MouseDown();
        MoveMouse(to);
        Step();
        MouseUp();
        Step();
    }

    void Press(ImGuiKey key)
    {
        ImGui::GetIO().AddKeyEvent(key, true);
        Step();
        ImGui::GetIO().AddKeyEvent(key, false);
        Steps();
    }

    void Chord(ImGuiKey modifier, ImGuiKey key)
    {
        // Dear ImGui swaps Ctrl and Super on macOS: the key that acts as Ctrl there is Cmd.
        if (modifier == ImGuiMod_Ctrl && ImGui::GetIO().ConfigMacOSXBehaviors)
        {
            modifier = ImGuiMod_Super;
        }
        ImGui::GetIO().AddKeyEvent(modifier, true);
        Step();
        Press(key);
        ImGui::GetIO().AddKeyEvent(modifier, false);
        Step();
    }

    void Type(const char* text)
    {
        ImGui::GetIO().AddInputCharactersUTF8(text);
        Steps();
    }

    ImVec2 Center() const { return ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f); }
    ImVec2 Outside() const { return ImVec2(800.0f, 650.0f); }

    // The visible window whose name starts so: the popups of Dear ImGui have generated names.
    ImGuiWindow* FindPopup(std::string_view prefix) const
    {
        for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows)
        {
            if (window->WasActive && std::string_view(window->Name).starts_with(prefix))
            {
                return window;
            }
        }
        return nullptr;
    }
};
