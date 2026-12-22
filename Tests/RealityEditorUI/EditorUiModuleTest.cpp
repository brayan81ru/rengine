#include <RealityEditorUI/Theme/FontRole.h>

#include <imgui.h>

#include <doctest/doctest.h>

// The editor is built on the docking branch of Dear ImGui (vcpkg feature docking-experimental).
#ifndef IMGUI_HAS_DOCK
#error "Dear ImGui was built without docking"
#endif

TEST_CASE("Dear ImGui has docking, and a new context does not turn it on")
{
    ImGuiContext* const context = ImGui::CreateContext();

    const ImGuiConfigFlags flags = ImGui::GetIO().ConfigFlags;
    CHECK((flags & ImGuiConfigFlags_DockingEnable) == 0);
    CHECK((flags & ImGuiConfigFlags_ViewportsEnable) == 0);

    ImGui::DestroyContext(context);
}

TEST_CASE("The public headers of the module are reachable from its users")
{
    CHECK(reality::editorui::GetFontSize(reality::editorui::FontRole::Body) == 15.0f);
}
