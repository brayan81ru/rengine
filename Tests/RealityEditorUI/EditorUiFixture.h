#pragma once

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <doctest/doctest.h>

// A theme with its fonts in a context of Dear ImGui that nothing renders: glyphs are rasterized as in an application,
// and their textures stay in memory.
struct EditorUiFixture
{
    reality::editorui::EditorTheme theme;
    ImGuiContext* context = ImGui::CreateContext();

    EditorUiFixture()
    {
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2(1280.0f, 720.0f);
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        theme.GetFonts().AddTo(*io.Fonts);
        theme.ApplyStyle(ImGui::GetStyle(), 1.0f);
    }

    ~EditorUiFixture()
    {
        // As a renderer would, so that the atlas may be destroyed.
        for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
        {
            if (texture->RefCount == 1)
            {
                texture->SetTexID(ImTextureID_Invalid);
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
        }
        ImGui::DestroyContext(context);
    }

    EditorUiFixture(const EditorUiFixture&) = delete;
    EditorUiFixture& operator=(const EditorUiFixture&) = delete;

    template <class Draw>
    void Frame(Draw&& draw)
    {
        ImGui::NewFrame();
        draw();
        ImGui::Render();
    }
};
