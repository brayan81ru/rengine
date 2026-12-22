#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityEditor/UI/EditorImGuiCustomization.h>
#include <RealityEditorUI/Theme/EditorSkin.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/ImGui/ImGuiSessionDesc.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>

#include "AllocationCounter.h"
#include "ImGuiFixture.h"
#include "MemoryLogSink.h"
#include "ScopedLogSink.h"

#include <doctest/doctest.h>

#include <imgui.h>

#include <memory>

using namespace reality::core;
using namespace reality::engine;
using reality::editor::EditorImGuiCustomization;
using reality::editorui::EditorTheme;
using reality::editorui::FontRole;

namespace
{

// The session of the editor, over simulated devices.
struct EditorSessionFixture
{
    EditorTheme theme;
    EditorImGuiCustomization customization{theme};
    FakeInputSource source;
    FakeClipboard clipboard;
    std::unique_ptr<ImGuiSession> session = ImGuiSession::Create(source, clipboard, {.customization = &customization});
    InputSystem input{session->GetInputSource()};
    reality::renderer::ImGuiProxy proxy;
    ImGuiFrameDesc desc{{1280, 720}, {1280, 720}, 1.0f / 60.0f};

    ~EditorSessionFixture()
    {
        CVarRegistry& cvars = CVarRegistry::Get();
        cvars.Clear("sys.Editor.Skin", CVarLayer::User);
        cvars.Clear("sys.ImGui.Scale", CVarLayer::User);
        cvars.DispatchChanges();
    }

    template <class Draw>
    void Frame(Draw&& draw)
    {
        input.Update();
        session->BeginFrame(desc);
        ImGui::Begin("Window");
        ImGui::TextUnformatted("Transform");
        draw();
        ImGui::End();
        CVarRegistry::Get().DispatchChanges();
        session->EndFrame(proxy);
    }

    void Frame()
    {
        Frame([] {});
    }

    static void Set(const char* name, const char* value)
    {
        REQUIRE(CVarRegistry::Get().SetFromText(name, value, CVarLayer::User) == CVarSetResult::Applied);
    }
};

ImVec4 TextColor()
{
    return ImGui::GetStyle().Colors[ImGuiCol_Text];
}

} // namespace

TEST_CASE("Editor session: its fonts, its style and docking inside the window")
{
    EditorSessionFixture f;
    REQUIRE(f.session != nullptr);
    f.Frame([&] {
        const ImGuiIO& io = ImGui::GetIO();
        CHECK((io.ConfigFlags & ImGuiConfigFlags_DockingEnable) != 0);
        CHECK((io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) == 0);
        CHECK(io.ConfigDragClickToInputText);
        CHECK(io.IniFilename == nullptr);
        CHECK(ImGui::GetFont() == f.theme.GetFonts().GetFont(FontRole::Body));
        CHECK(ImGui::GetFontSize() == 15.0f);
        CHECK(ImGui::GetStyle().FramePadding.x == 7.0f);
    });
}

TEST_CASE("Editor session: the skin and the scale change while running, with glyphs of the new size")
{
    EditorSessionFixture f;
    f.Frame();
    f.Frame();
    CHECK(f.proxy.textures.empty());
    CHECK(TextColor().x == doctest::Approx(192.0f / 255.0f));

    f.Set("sys.Editor.Skin", "Reality High Contrast");
    f.Frame(); // Dispatches.
    f.Frame();
    CHECK(f.theme.GetSkin().name == "Reality High Contrast");
    CHECK(TextColor().x == doctest::Approx(245.0f / 255.0f));

    for (const float scale : {1.5f, 2.0f, 1.0f})
    {
        CAPTURE(scale);
        f.Set("sys.ImGui.Scale", std::to_string(scale).c_str());
        bool hasUploaded = false;
        f.Frame();
        hasUploaded = !f.proxy.textures.empty();
        f.Frame([&] {
            CHECK(ImGui::GetStyle().FramePadding.x == 7.0f * scale);
            CHECK(f.theme.GetScale() == scale);
            // Rasterized at the size in which it is drawn: GetFontSize rounds 15 * scale to whole pixels.
            CHECK(ImGui::GetFontBaked()->Size == ImGui::GetFontSize());
            CHECK(ImGui::GetFontSize() == doctest::Approx(15.0f * scale).epsilon(0.04));
        });
        // 15 px was rasterized before the first change, so only new sizes upload.
        CHECK((hasUploaded || scale == 1.0f));
    }
}

TEST_CASE("Editor session: the density of the framebuffer reaches the glyphs")
{
    EditorSessionFixture f;
    f.desc.framebufferSize = {2560, 1440};
    f.desc.contentScale = 2.0f; // As in macOS: the screen coordinates already have it.
    f.Frame();
    f.Frame([&] {
        CHECK(f.theme.GetScale() == 1.0f);
        CHECK(ImGui::GetFontBaked()->RasterizerDensity == 2.0f);
    });

    f.desc.framebufferSize = {1280, 720};
    f.desc.contentScale = 1.5f; // As in Windows: they do not.
    f.Frame();
    f.Frame([&] {
        CHECK(f.theme.GetScale() == 1.5f);
        CHECK(ImGui::GetStyle().FontScaleMain == 1.5f);
    });
}

TEST_CASE("Editor session: a skin that does not exist keeps the current one and is logged once")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    EditorSessionFixture f;
    f.Frame();
    f.Set("sys.Editor.Skin", "Nothing");
    f.Frame();
    f.Frame();
    f.Set("sys.Editor.Skin", "Neither");
    f.Frame();
    f.Frame();
    CHECK(f.theme.GetSkin().name == "Reality Dark");
    int warnings = 0;
    for (const auto& entry : sink->m_entries)
    {
        warnings += entry.m_message.find("sys.Editor.Skin") != std::string::npos ? 1 : 0;
    }
    CHECK(warnings == 1);
}

TEST_CASE("Editor session: the skin set before the session is the one it starts with")
{
    EditorSessionFixture::Set("sys.Editor.Skin", "Reality High Contrast");
    EditorSessionFixture f;
    CHECK(f.theme.GetSkin().name == "Reality High Contrast");
    f.Frame([] { CHECK(TextColor().x == doctest::Approx(245.0f / 255.0f)); });
}

TEST_CASE("Editor session: asking whether the style is outdated does not allocate")
{
    EditorSessionFixture f;
    f.Set("sys.Editor.Skin", "Reality High Contrast"); // Longer than the small buffer of a string.
    f.Frame();
    f.Frame();
    const std::size_t before = AllocationCounter::GetCount();
    for (int i = 0; i < 100; ++i)
    {
        CHECK_FALSE(f.customization.IsStyleOutdated());
    }
    CHECK(AllocationCounter::GetCount() == before);
}
