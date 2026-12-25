#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEditor/Console/CVarList.h>
#include <RealityEditor/Console/CVarPanel.h>
#include <RealityEditor/Console/ConsolePanel.h>

#include "AllocationCounter.h"
#include "EditorUiFixture.h"

#include <doctest/doctest.h>

#include <imgui.h>

using namespace reality::core;
using reality::editor::ConsolePanel;
using reality::editor::CVarList;
using reality::editor::CVarPanel;

TEST_CASE("CVarList: categories and labels from the name, and search in the name and the help")
{
    CVarRegistry registry;
    const CVar<std::int32_t> resolution("r.Shadows.CSM.MaxResolution", 1, "Texels.", CVarFlags::None, registry);
    const CVar<bool> enabled("sys.Enabled", true, "Whether it glows.", CVarFlags::None, registry);

    CVarList list;
    list.Refresh(registry, "");
    REQUIRE(list.GetRows().size() == 2);
    CHECK(list.GetRows()[0].category == "Rendering / Shadows");
    CHECK(list.GetRows()[0].label == "CSM Max Resolution");
    CHECK(list.GetRows()[1].category == "System");

    list.Refresh(registry, "GLOWS");
    REQUIRE(list.GetRows().size() == 1);
    CHECK(list.GetRows()[0].name == "sys.Enabled");
}

TEST_CASE_FIXTURE(EditorUiFixture, "ConsolePanel: a written line sets the CVar, and idle panels do not allocate")
{
    CVarRegistry registry;
    const CVar<std::int32_t> thickness("r.Test.Thickness", 2, "Pixels.", CVarFlags::None, registry);
    ConsolePanel console(registry);
    CVarPanel variables(registry);
    const auto frame = [&] {
        console.Update();
        Frame([&] {
            ImGui::SetNextWindowSize(ImVec2(900.0f, 600.0f));
            ImGui::Begin("Console");
            console.Draw();
            ImGui::End();
            ImGui::SetNextWindowSize(ImVec2(360.0f, 600.0f));
            ImGui::Begin("CVars");
            variables.Draw();
            ImGui::End();
        });
    };
    const auto frames = [&] {
        for (int i = 0; i < 4; ++i)
        {
            frame();
        }
    };

    console.FocusInput();
    frames();
    ImGui::GetIO().AddInputCharactersUTF8("r.Test.Thickness 7");
    frames();
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
    frame();
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
    frames();
    CHECK(thickness.Get() == 7);
    CHECK(registry.GetActiveLayer("r.Test.Thickness") == CVarLayer::Runtime);

    const std::size_t before = AllocationCounter::GetCount();
    frames();
    CHECK(AllocationCounter::GetCount() == before);
}
