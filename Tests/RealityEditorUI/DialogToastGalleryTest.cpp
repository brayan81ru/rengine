#include "WidgetDriver.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Gallery/WidgetGallery.h>
#include <RealityEditorUI/Icons/IconCodepoint.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorSkins.h>
#include <RealityEditorUI/Toasts/ToastManager.h>

#include <algorithm>
#include <ostream>
#include <string>
#include <vector>

using namespace reality::editorui;

namespace
{

// Built member by member: a partial designated initializer of these descriptions does not build with -Wextra in Clang.
DialogManager::ConfirmDesc Confirm(const char* title, bool isDestructive = false)
{
    DialogManager::ConfirmDesc desc;
    desc.title = title;
    desc.message = "?";
    desc.isDestructive = isDestructive;
    return desc;
}

DialogManager::PromptDesc Prompt(const char* title, const char* value = "")
{
    DialogManager::PromptDesc desc;
    desc.title = title;
    desc.label = "Name";
    desc.value = value;
    return desc;
}

struct DialogDriver : WidgetDriver
{
    DialogManager dialogs;

    void Run(int count = 4)
    {
        for (int index = 0; index < count; ++index)
        {
            Frame([this] { dialogs.Draw(); });
        }
    }

    ImGuiWindow* Window() const { return FindPopup("##RealityEditorDialog"); }

    void Key(ImGuiKey key)
    {
        ImGui::GetIO().AddKeyEvent(key, true);
        Run(1);
        ImGui::GetIO().AddKeyEvent(key, false);
        Run();
    }

    // The buttons are at the bottom, aligned to the right: 0 is the last one.
    void ClickButton(int fromRight)
    {
        const ImGuiWindow* const window = Window();
        REQUIRE(window != nullptr);
        const float width = theme.GetMetrics().dialogButtonWidth;
        const ImGuiStyle& style = ImGui::GetStyle();
        const float height = theme.GetFonts().GetFont(FontRole::Body) != nullptr
                                 ? GetFontSize(FontRole::Body) + style.FramePadding.y * 2.0f
                                 : 20.0f;
        ImGui::GetIO().AddMousePosEvent(window->Pos.x + window->Size.x - style.WindowPadding.x - width * 0.5f
                                            - static_cast<float>(fromRight) * (width + style.ItemSpacing.x),
                                        window->Pos.y + window->Size.y - style.WindowPadding.y - height * 0.5f);
        Run(1);
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        Run(1);
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        Run();
    }
};

} // namespace

TEST_CASE_FIXTURE(DialogDriver, "A dialog asked for from the callback of another works, and each callback runs once")
{
    int first = 0;
    int second = 0;
    int third = 0;
    int cancelled = 0;
    dialogs.ShowConfirm(Confirm("First"), [&] {
        ++first;
        dialogs.ShowConfirm(
            Confirm("Second", true),
            [&] {
                ++second;
                dialogs.ShowPrompt(Prompt("Third", "a"),
                                   [&](const std::string& value) {
                                       ++third;
                                       CHECK(value == "ab");
                                   },
                                   [&] { ++cancelled; });
            },
            [&] { ++cancelled; });
    }, [&] { ++cancelled; });
    CHECK(dialogs.GetPendingCount() == 1);
    Run();

    ClickButton(0);
    CHECK(first == 1);
    CHECK(dialogs.GetPendingCount() == 1);
    ClickButton(0);
    CHECK(second == 1);
    // The prompt takes the keyboard on its own.
    Key(ImGuiKey_End);
    ImGui::GetIO().AddInputCharactersUTF8("b");
    Run();
    Key(ImGuiKey_Enter);
    CHECK(third == 1);
    CHECK(dialogs.GetPendingCount() == 0);
    Run();
    CHECK(Window() == nullptr);
    CHECK(first == 1);
    CHECK(second == 1);
    CHECK(cancelled == 0);
}

TEST_CASE_FIXTURE(DialogDriver, "Dialogs are shown in order, Escape cancels, and Clear discards without callbacks")
{
    std::vector<int> calls;
    dialogs.ShowConfirm(Confirm("A"), [&] { calls.push_back(1); }, [&] { calls.push_back(-1); });
    dialogs.ShowPrompt(Prompt("B"), [&](const std::string&) { calls.push_back(2); }, [&] { calls.push_back(-2); });
    dialogs.ShowCustom("C", [] { ImGui::TextUnformatted("Content"); }, [&] { calls.push_back(-3); });
    dialogs.ShowMessage("D", "Message");
    CHECK(dialogs.GetPendingCount() == 4);
    Run();
    Key(ImGuiKey_Escape);
    Key(ImGuiKey_Escape);
    Key(ImGuiKey_Escape);
    CHECK(calls == std::vector<int>{-1, -2, -3});
    CHECK(dialogs.GetPendingCount() == 1);
    ClickButton(0);
    CHECK(dialogs.GetPendingCount() == 0);

    dialogs.ShowConfirm(Confirm("E"), [&] { calls.push_back(5); }, [&] { calls.push_back(-5); });
    dialogs.ShowMessage("F", "");
    Run();
    dialogs.Clear();
    CHECK(dialogs.GetPendingCount() == 0);
    Run();
    CHECK(Window() == nullptr);
    CHECK(calls.size() == 3);

    // A dialog that clears the manager while it is drawn.
    dialogs.ShowCustom("G", [this] { dialogs.Clear(); }, [&] { calls.push_back(-7); });
    Run();
    CHECK(dialogs.GetPendingCount() == 0);
    CHECK(Window() == nullptr);
    CHECK(calls.size() == 3);
}

TEST_CASE_FIXTURE(DialogDriver, "A prompt does not accept a text that is not valid")
{
    int accepted = 0;
    dialogs.ShowPrompt(Prompt("Name"), [&](const std::string&) { ++accepted; });
    Run();
    Key(ImGuiKey_Enter);
    CHECK(accepted == 0);
    ClickButton(0);
    CHECK(accepted == 0);
    CHECK(dialogs.GetPendingCount() == 1);

    dialogs.Clear();
    DialogManager::PromptDesc validated = Prompt("Name", "bad");
    validated.validate = [](const std::string& value) { return value == "bad" ? std::string("Taken") : std::string(); };
    dialogs.ShowPrompt(validated, [&](const std::string&) { ++accepted; });
    Run();
    ClickButton(0);
    CHECK(accepted == 0);
}

TEST_CASE_FIXTURE(WidgetDriver, "Toasts go away on their own, and at most six are kept")
{
    ToastManager toasts;
    const auto run = [this, &toasts](int count) {
        for (int index = 0; index < count; ++index)
        {
            Frame([&toasts] { toasts.Draw(ImVec2(10.0f, 10.0f)); });
        }
    };
    for (int index = 0; index < 8; ++index)
    {
        toasts.Show(MessageSeverity::Warning, "Title " + std::to_string(index), "Message");
    }
    CHECK(toasts.GetCount() == 6);
    run(5); // 2 of the 4 seconds.
    CHECK(toasts.GetCount() == 6);

    // The one under the mouse stops counting.
    ImGui::GetIO().AddMousePosEvent(60.0f, 30.0f);
    run(20);
    CHECK(toasts.GetCount() == 1);
    ImGui::GetIO().AddMousePosEvent(800.0f, 600.0f);
    run(12);
    CHECK(toasts.GetCount() == 0);

    auto& registry = reality::core::CVarRegistry::Get();
    registry.SetFromText("sys.Editor.Toasts.Enabled", "false", reality::core::CVarLayer::Runtime);
    toasts.Show(MessageSeverity::Info, "Not kept");
    CHECK(toasts.GetCount() == 0);
    registry.SetFromText("sys.Editor.Toasts.Enabled", "true", reality::core::CVarLayer::Runtime);
    toasts.Show(MessageSeverity::Info, "Kept");
    CHECK(toasts.GetCount() == 1);
}

TEST_CASE_FIXTURE(WidgetDriver, "The gallery shows every widget and icon in both skins")
{
    DialogManager dialogs;
    ToastManager toasts;
    WidgetGallery gallery;
    ImGui::GetIO().DisplaySize = ImVec2(1600.0f, 2000.0f);
    gallery.SetOpen(true);

    for (const EditorSkin& skin : GetEditorSkins())
    {
        CAPTURE(skin.name);
        REQUIRE(theme.SetSkin(skin.name));
        theme.ApplyStyle(ImGui::GetStyle(), 1.0f);
        const auto draw = [&] { gallery.Draw(dialogs, toasts); };
        for (int index = 0; index < 4; ++index)
        {
            Frame(draw);
        }

        std::string log;
        ImGui::NewFrame();
        ImGui::LogToBuffer();
        draw();
        log = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::Render();

        for (const char* name :
             {"CheckboxField", "NumericField", "VectorField 2", "VectorField 3", "VectorField 4", "ColorField rgb",
              "ColorField hdr", "ComboField", "TextField", "TextAreaField", "SearchField", "Button", "ToolbarText",
              "MutedText", "SectionHeader", "MenuItem", "ToggleMenuItem", "ContextMenu", "Splitter", "Dialogs",
              "toast", "Normal", "Disabled", "Mixed", "Narrow", "ArrowLeft", "axisZ"})
        {
            CAPTURE(std::string(name));
            CHECK(log.find(name) != std::string::npos);
        }
        CHECK(log.find(skin.name) != std::string::npos);

        // Each icon, as the gallery draws it: a quad with the glyph of that size.
        const float side = GetFontSize(FontRole::Body) + ImGui::GetStyle().FramePadding.y * 2.0f;
        ImDrawList reference(ImGui::GetDrawListSharedData());
        ImGui::NewFrame();
        draw();
        reference._ResetForNewFrame();
        reference.PushClipRectFullScreen();
        for (int icon = 1; icon < static_cast<int>(Icon::Count); ++icon)
        {
            DrawIcon(reference, static_cast<Icon>(icon), ImVec2(0.0f, 0.0f), side, IM_COL32_WHITE);
        }
        ImGui::Render();
        REQUIRE(reference.VtxBuffer.Size == 4 * (static_cast<int>(Icon::Count) - 1));

        std::vector<ImVec2> drawn;
        for (const ImDrawList* list : ImGui::GetDrawData()->CmdLists)
        {
            for (const ImDrawVert& vertex : list->VtxBuffer)
            {
                drawn.push_back(vertex.uv);
            }
        }
        for (int icon = 1; icon < static_cast<int>(Icon::Count); ++icon)
        {
            CAPTURE(icon);
            const ImVec2 uv = reference.VtxBuffer[(icon - 1) * 4].uv;
            CHECK(std::ranges::any_of(drawn, [uv](ImVec2 other) { return other.x == uv.x && other.y == uv.y; }));
        }
    }
}
