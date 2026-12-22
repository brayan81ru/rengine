#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Input/ICursor.h>
#include <RealityEngine/ImGui/IImGuiCustomization.h>
#include <RealityEngine/ImGui/ImGuiSessionDesc.h>

#include "ImGuiFixture.h"

#include <doctest/doctest.h>

#include <imgui.h>

#include <memory>

using namespace reality::core;
using namespace reality::engine;

namespace
{

struct FakeCursor final : ICursor
{
    void SetShape(CursorShape value) override
    {
        shape = value;
        ++calls;
    }

    CursorShape shape = CursorShape::Arrow;
    int calls = 0;
};

struct FakeCustomization final : IImGuiCustomization
{
    void Setup(ImGuiIO& io) override
    {
        ++setups;
        io.ConfigDragClickToInputText = true;
    }

    bool IsStyleOutdated() override
    {
        ++asked;
        return isOutdated;
    }

    void ApplyStyle(ImGuiStyle& style, float scale) override
    {
        ++applied;
        appliedScale = scale;
        receivedPadding = style.WindowPadding.x;
        receivedFontScale = style.FontScaleMain;
        style.FramePadding.x = 11.0f;
        isOutdated = false;
    }

    int setups = 0;
    int asked = 0;
    int applied = 0;
    float appliedScale = 0.0f;
    float receivedPadding = 0.0f;
    float receivedFontScale = 0.0f;
    bool isOutdated = false;
};

struct LookFixture
{
    FakeCustomization customization;
    FakeCursor cursor;
    FakeInputSource source;
    FakeClipboard clipboard;
    std::unique_ptr<ImGuiSession> session = ImGuiSession::Create(source, clipboard, {&customization, &cursor});
    InputSystem input{session->GetInputSource()};
    reality::renderer::ImGuiProxy proxy;
    ImGuiFrameDesc desc{{1280, 720}, {1280, 720}, 1.0f / 60.0f};

    template <class Draw>
    void Frame(Draw&& draw)
    {
        input.Update();
        session->BeginFrame(desc);
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(300.0f, 200.0f));
        ImGui::Begin("Window");
        draw();
        ImGui::End();
        session->EndFrame(proxy);
    }

    void Frame()
    {
        Frame([] {});
    }

    void MoveMouse(double x, double y)
    {
        source.Push({.type = InputEventType::MouseMoved, .vector = {x, y}});
    }
};

} // namespace

TEST_CASE("ImGui look: set up once, styled at the start, when outdated and when the scale changes")
{
    LookFixture f;
    CHECK(f.customization.setups == 1);
    CHECK(f.customization.applied == 1);
    CHECK(f.customization.appliedScale == 1.0f);

    f.Frame();
    f.Frame();
    CHECK(f.customization.asked == 2);
    CHECK(f.customization.applied == 1);
    CHECK(ImGui::GetStyle().FramePadding.x == 11.0f);

    f.customization.isOutdated = true;
    f.Frame();
    CHECK(f.customization.applied == 2);

    f.desc.contentScale = 2.0f;
    f.Frame();
    CHECK(f.customization.applied == 3);
    CHECK(f.customization.appliedScale == 2.0f);
    CHECK(f.customization.receivedFontScale == 2.0f);
    CHECK(f.customization.receivedPadding == 16.0f); // Twice the default of Dear ImGui.

    // A framebuffer denser than the window already has the scale of the display.
    f.desc.framebufferSize = {2560, 1440};
    f.Frame();
    CHECK(f.customization.appliedScale == 1.0f);
    CHECK(f.customization.setups == 1);
}

TEST_CASE("ImGui look: the scale of the system multiplies the CVar, within its limits and never below one")
{
    CVarRegistry& cvars = CVarRegistry::Get();
    REQUIRE(cvars.SetFromText("sys.ImGui.Scale", "3", CVarLayer::User) == CVarSetResult::Applied);
    {
        LookFixture f;
        CHECK(f.customization.appliedScale == 3.0f);
        f.desc.contentScale = 2.0f;
        f.Frame();
        CHECK(f.customization.appliedScale == 4.0f);
        f.desc.contentScale = 0.5f;
        f.Frame();
        CHECK(f.customization.appliedScale == 3.0f);
    }
    cvars.Clear("sys.ImGui.Scale", CVarLayer::User);
}

TEST_CASE("ImGui look: the cursor has the shape that Dear ImGui asks for while the mouse is its own")
{
    LookFixture f;
    CHECK((ImGui::GetIO().BackendFlags & ImGuiBackendFlags_HasMouseCursors) != 0);
    f.Frame();
    f.MoveMouse(1000.0, 600.0);
    f.Frame();
    f.Frame();
    CHECK(f.cursor.calls == 0);

    const auto hand = [] { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); };
    f.MoveMouse(100.0, 100.0);
    f.Frame(hand);
    f.Frame(hand);
    CHECK(f.cursor.shape == CursorShape::Hand);
    f.Frame([] { ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW); });
    CHECK(f.cursor.shape == CursorShape::ResizeHorizontal);

    // Outside: an Arrow once, and then the shape is of the application again.
    f.MoveMouse(1000.0, 600.0);
    f.Frame();
    f.Frame();
    CHECK(f.cursor.shape == CursorShape::Arrow);
    const int calls = f.cursor.calls;
    f.Frame();
    CHECK(f.cursor.calls == calls);

    // Captured by the game.
    f.MoveMouse(100.0, 100.0);
    f.Frame(hand);
    f.Frame(hand);
    REQUIRE(f.cursor.shape == CursorShape::Hand);
    f.input.SetCursorMode(CursorMode::Captured);
    f.Frame(hand);
    CHECK(f.cursor.shape == CursorShape::Arrow);

    // Destroying the session gives the cursor back.
    f.input.SetCursorMode(CursorMode::Normal);
    f.MoveMouse(100.0, 100.0);
    f.Frame(hand);
    f.Frame(hand);
    REQUIRE(f.cursor.shape == CursorShape::Hand);
    f.session.reset();
    CHECK(f.cursor.shape == CursorShape::Arrow);
}
