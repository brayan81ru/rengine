#include <RealityEditorUI/Panels/PanelHost.h>

#include "EditorUiFixture.h"

#include <doctest/doctest.h>
#include <imgui_internal.h>

#include <string>

using namespace reality::editorui;

namespace
{

struct DockingFixture : EditorUiFixture
{
    DockingFixture() { ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable; }

    void Draw(PanelHost& panels, int frames = 3)
    {
        for (int i = 0; i < frames; ++i)
        {
            Frame([&] { panels.Draw(ImVec2(0.0f, 0.0f), ImVec2(1280.0f, 720.0f)); });
        }
    }
};

void Add(PanelHost& panels, const char* id, PanelRegion region)
{
    panels.AddPanel({.id = id, .title = id, .region = region, .draw = [] {}});
}

ImVec2 PositionOf(const char* name)
{
    const ImGuiWindow* window = ImGui::FindWindowByName(name);
    REQUIRE(window != nullptr);
    return window->Pos;
}

} // namespace

TEST_CASE("PanelHost: the right column has the whole height and the bottom panel is only under the center")
{
    DockingFixture f;
    PanelHost panels;
    Add(panels, "top", PanelRegion::RightTop);
    Add(panels, "bottom", PanelRegion::RightBottom);
    Add(panels, "console", PanelRegion::Bottom);
    f.Draw(panels);

    const ImVec2 center = panels.GetCentralSize();
    const ImVec2 top = PositionOf("top###top");
    const ImVec2 console = PositionOf("console###console");
    CHECK(panels.GetCentralPosition().x == 0.0f);
    CHECK(top.x >= center.x);
    CHECK(top.y == 0.0f);
    CHECK(PositionOf("bottom###bottom").y > 0.0f);
    CHECK(console.x == 0.0f);
    CHECK(console.y >= center.y);
    CHECK(ImGui::FindWindowByName("console###console")->Size.x <= center.x + 1.0f);
}

TEST_CASE("PanelHost: a panel added after the layout was saved does not discard it")
{
    std::string saved;
    ImVec2 center;
    {
        DockingFixture f;
        PanelHost panels;
        Add(panels, "top", PanelRegion::RightTop);
        Add(panels, "console", PanelRegion::Bottom);
        f.Draw(panels);
        panels.SetVisible("console", false);
        f.Draw(panels);
        center = panels.GetCentralSize();
        saved = panels.SaveLayout();
    }
    DockingFixture f;
    PanelHost panels;
    Add(panels, "top", PanelRegion::RightTop);
    Add(panels, "console", PanelRegion::Bottom);
    Add(panels, "added", PanelRegion::RightTop);
    CHECK_FALSE(panels.LoadLayout("something else"));
    REQUIRE(panels.LoadLayout(saved));
    f.Draw(panels);
    CHECK_FALSE(panels.IsVisible("console"));
    CHECK(panels.IsVisible("added"));
    CHECK(panels.GetCentralSize().x == center.x);
    CHECK(panels.GetCentralSize().y == center.y);
    CHECK(ImGui::FindWindowByName("added###added")->DockId == ImGui::FindWindowByName("top###top")->DockId);
}
