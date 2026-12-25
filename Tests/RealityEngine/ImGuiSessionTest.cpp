#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEngine/ImGui/DebugText.h>
#include <RealityEngine/ImGui/ImGuiImages.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityEngine/Stats/StatsOverlay.h>
#include <RealityRenderer/Scene/CameraProxy.h>

#include "AllocationCounter.h"
#include "ImGuiFixture.h"

#include <doctest/doctest.h>

#include <imgui.h>

#include <cstddef>
#include <string>
#include <vector>

using namespace reality::core;
using namespace reality::engine;
using reality::renderer::ImGuiProxy;

namespace
{

// A window with the focus, at the top left corner.
void DrawWindow()
{
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(300.0f, 200.0f), ImGuiCond_Once);
    ImGui::Begin("Window");
    ImGui::TextUnformatted("text");
    ImGui::End();
}

void RequireValidIndices(const ImGuiProxy& proxy)
{
    for (const std::uint32_t index : proxy.indices)
    {
        REQUIRE(index < proxy.vertices.size());
    }
    for (const auto& draw : proxy.draws)
    {
        REQUIRE(draw.firstIndex + draw.indexCount <= proxy.indices.size());
        REQUIRE(draw.indexCount % 3 == 0);
        REQUIRE(draw.texture != reality::renderer::ImGuiTextureId::Invalid);
    }
}

} // namespace

TEST_CASE("ImGui: the atlas is given in the first frame and not again")
{
    ImGuiFixture f;
    f.Frame(DrawWindow);
    REQUIRE(f.proxy.textures.size() == 1);
    const auto& atlas = f.proxy.textures.front();
    CHECK(atlas.pixels.size() == std::size_t{atlas.width} * atlas.height * 4);
    CHECK_FALSE(f.proxy.draws.empty());
    CHECK(f.proxy.displaySize == glm::vec2(1280.0f, 720.0f));
    RequireValidIndices(f.proxy);

    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    CHECK(f.proxy.textures.empty());
    CHECK_FALSE(f.proxy.draws.empty());
}

// Dear ImGui is built with docking for the editor: it must not reach the tools of the applications on its own.
TEST_CASE("ImGui: a session turns on neither docking nor windows of the system")
{
    ImGuiFixture f;
    f.Frame(DrawWindow);
    const ImGuiConfigFlags flags = ImGui::GetIO().ConfigFlags;
    CHECK((flags & ImGuiConfigFlags_DockingEnable) == 0);
    CHECK((flags & ImGuiConfigFlags_ViewportsEnable) == 0);
}

TEST_CASE("ImGui: indices stay valid with more than 65536 vertices")
{
    ImGuiFixture f;
    f.Frame([] {
        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        for (int i = 0; i < 20000; ++i)
        {
            const float x = static_cast<float>(i % 200) * 6.0f;
            const float y = static_cast<float>(i / 200) * 6.0f;
            list.AddRectFilled(ImVec2(x, y), ImVec2(x + 4.0f, y + 4.0f), IM_COL32_WHITE);
        }
    });
    CHECK(f.proxy.vertices.size() >= 80000);
    CHECK(f.proxy.indices.size() >= 120000);
    RequireValidIndices(f.proxy);
}

TEST_CASE("ImGui: an empty window draws nothing, and the proxy does not change after EndFrame")
{
    ImGuiFixture f;
    f.desc.windowSize = {};
    f.desc.framebufferSize = {};
    f.desc.seconds = 0.0f;
    f.Frame(DrawWindow);
    CHECK(f.proxy.displaySize == glm::vec2(0.0f));
    CHECK(f.proxy.draws.empty());

    f.desc = {{1280, 720}, {2560, 1440}, 1.0f / 60.0f};
    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    const std::size_t vertices = f.proxy.vertices.size();
    const std::size_t draws = f.proxy.draws.size();
    REQUIRE(vertices != 0);
    f.input.Update();
    f.session->BeginFrame(f.desc);
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(10, 10), IM_COL32_WHITE);
    CHECK(f.proxy.vertices.size() == vertices);
    CHECK(f.proxy.draws.size() == draws);
    f.session->EndFrame(f.proxy);
    CHECK(f.proxy.vertices.size() == 4); // Only what this frame drew.
}

TEST_CASE("ImGui: callbacks and textures from outside are left out")
{
    ImGuiFixture f;
    const auto draw = [] {
        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        list.AddCallback([](const ImDrawList*, const ImDrawCmd*) {}, nullptr);
        list.AddImage(ImTextureRef(static_cast<ImTextureID>(1234)), ImVec2(0, 0), ImVec2(10, 10));
    };
    f.Frame(draw);
    f.Frame(draw);
    CHECK(f.proxy.draws.empty());
}

TEST_CASE("ImGui: the images of the engine are drawn, and their assets listed once")
{
    ImGuiFixture f;
    ImGuiImages& images = f.session->GetImages();
    const auto reserved = images.Reserve();
    const auto first = images.GetAsset(AssetId{11});
    const auto second = images.GetAsset(AssetId{22});
    CHECK(reality::renderer::IsExternal(reserved));
    CHECK(reserved != images.Reserve());
    CHECK(first != reserved);
    CHECK(first != second);
    CHECK(images.GetAsset(AssetId{11}) == first);
    CHECK(images.GetAsset(AssetId{}) == reality::renderer::ImGuiTextureId::Invalid);

    const auto draw = [&] {
        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        for (const auto id : {second, reserved, first, second})
        {
            list.AddImage(ImTextureRef(static_cast<ImTextureID>(id)), ImVec2(0, 0), ImVec2(10, 10));
        }
    };
    for (int frame = 0; frame < 2; ++frame)
    {
        f.Frame(draw);
        CHECK(f.proxy.draws.size() == 4);
        REQUIRE(f.proxy.assets.size() == 2);
        CHECK(f.proxy.assets[0].id == second);
        CHECK(f.proxy.assets[0].asset == AssetId{22});
        CHECK(f.proxy.assets[1].id == first);
        CHECK(f.proxy.assets[1].asset == AssetId{11});
    }
    f.Frame();
    CHECK(f.proxy.assets.empty());
}

TEST_CASE("ImGui: an image with pixels is given once, drawn, and released once")
{
    using reality::renderer::ImGuiTextureId;
    ImGuiFixture f;
    f.Frame(DrawWindow); // The atlas.
    ImGuiImages& images = f.session->GetImages();
    ImGuiTextureId id = ImGuiTextureId::Invalid;
    const auto draw = [&] {
        ImGui::GetBackgroundDrawList()->AddImage(ImTextureRef(static_cast<ImTextureID>(id)), ImVec2(0, 0), ImVec2(9, 9));
    };
    f.Frame([&] {
        id = images.Create(2, 1, std::vector<std::byte>(8, std::byte{7}));
        images.Release(images.Create(1, 1, std::vector<std::byte>(4))); // Never given.
        draw();
    });
    CHECK_FALSE(reality::renderer::IsExternal(id));
    REQUIRE(f.proxy.textures.size() == 1);
    CHECK(f.proxy.textures[0].id == id);
    CHECK(f.proxy.textures[0].width == 2);
    CHECK(f.proxy.textures[0].height == 1);
    CHECK(f.proxy.textures[0].pixels == std::vector<std::byte>(8, std::byte{7}));
    REQUIRE(f.proxy.draws.size() == 1);
    CHECK(f.proxy.draws[0].texture == id);

    f.Frame(draw);
    CHECK(f.proxy.textures.empty());
    CHECK(f.proxy.draws.size() == 1);

    images.Release(id);
    images.Release(ImGuiTextureId::Invalid);
    f.desc.windowSize = {}; // Also while minimized.
    f.desc.framebufferSize = {};
    f.Frame();
    REQUIRE(f.proxy.textures.size() == 1);
    CHECK(f.proxy.textures[0].id == id);
    CHECK(f.proxy.textures[0].pixels.empty());
}

TEST_CASE("ImGui: sys.ImGui.Enabled false gives no session")
{
    CVarRegistry& cvars = CVarRegistry::Get();
    REQUIRE(cvars.SetFromText("sys.ImGui.Enabled", "false", CVarLayer::Project) == CVarSetResult::Applied);
    FakeInputSource source;
    FakeClipboard clipboard;
    CHECK(ImGuiSession::Create(source, clipboard) == nullptr);
    cvars.Clear("sys.ImGui.Enabled", CVarLayer::Project);
}

TEST_CASE("ImGui: with the focus, the game gets no presses, text nor wheel, and the releases of what it saw")
{
    ImGuiFixture f;
    f.Frame();
    f.Press(Key::A); // Before the window exists: the game sees it.
    f.Frame();
    CHECK(f.input.IsKeyDown(Key::A));
    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    REQUIRE(f.session->WantsKeyboard());

    f.Press(Key::W);
    f.Type(U"w");
    f.Frame(DrawWindow);
    CHECK_FALSE(f.input.IsKeyDown(Key::W));
    CHECK(f.input.GetText().empty());
    CHECK(f.input.IsKeyDown(Key::A));

    f.Release(Key::A);
    f.Release(Key::W);
    f.Frame(DrawWindow);
    CHECK(f.input.WasKeyReleased(Key::A));
    CHECK_FALSE(f.input.WasKeyReleased(Key::W));
    CHECK_FALSE(f.input.IsKeyDown(Key::A));
}

TEST_CASE("ImGui: over a window the mouse is not of the game, and a click outside gives the keyboard back")
{
    ImGuiFixture f;
    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    f.MoveMouse(100.0, 100.0);
    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    REQUIRE(f.session->WantsMouse());

    f.MoveMouse(120.0, 110.0);
    f.Button(MouseButton::Left, true);
    f.source.Push({.type = InputEventType::MouseScrolled, .vector = {0.0, 1.0}});
    f.Frame(DrawWindow);
    CHECK(f.input.GetMouseDelta() == glm::vec2(0.0f));
    CHECK(f.input.GetMousePosition() == glm::vec2(120.0f, 110.0f));
    CHECK(f.input.GetScrollDelta() == glm::vec2(0.0f));
    CHECK_FALSE(f.input.IsMouseButtonDown(MouseButton::Left));
    f.Button(MouseButton::Left, false);
    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    CHECK_FALSE(f.input.WasMouseButtonReleased(MouseButton::Left));

    for (const MouseButton button : {MouseButton::Right, MouseButton::Left})
    {
        CAPTURE(static_cast<int>(button));
        // The focus on the window again.
        f.Frame([] {
            ImGui::SetWindowFocus("Window");
            DrawWindow();
        });
        f.Frame(DrawWindow);
        REQUIRE(f.session->WantsKeyboard());
        f.MoveMouse(900.0, 500.0);
        f.Frame(DrawWindow);
        f.Frame(DrawWindow);
        f.Button(button, true);
        f.Frame(DrawWindow);
        CHECK(f.input.WasMouseButtonPressed(button));
        f.Button(button, false);
        f.Frame(DrawWindow);
        f.Frame(DrawWindow);
        CHECK_FALSE(f.session->WantsKeyboard());
        f.MoveMouse(100.0, 100.0);
        f.Frame(DrawWindow);
    }
}

TEST_CASE("ImGui: with the cursor captured, everything is of the game")
{
    ImGuiFixture f;
    f.Frame(DrawWindow);
    f.Frame(DrawWindow);
    REQUIRE(f.session->WantsKeyboard());
    f.input.SetCursorMode(CursorMode::Captured);
    CHECK(f.source.GetCursorMode() == CursorMode::Captured);

    f.Press(Key::W);
    f.Type(U"w");
    f.MoveMouse(100.0, 100.0);
    f.Button(MouseButton::Left, true);
    f.Frame([] {
        CHECK_FALSE(ImGui::IsKeyDown(ImGuiKey_W));
        CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Left));
        DrawWindow();
    });
    CHECK(f.input.IsKeyDown(Key::W));
    CHECK(f.input.IsMouseButtonDown(MouseButton::Left));
    CHECK_FALSE(f.input.GetText().empty());
    CHECK_FALSE(f.session->WantsMouse());

    f.Release(Key::W);
    f.Button(MouseButton::Left, false);
    f.Frame(DrawWindow);
    CHECK(f.input.WasKeyReleased(Key::W));
    CHECK(f.input.WasMouseButtonReleased(MouseButton::Left));
}

TEST_CASE("ImGui: after losing the focus of the application nothing is down")
{
    ImGuiFixture f;
    f.Frame();
    // Dear ImGui swaps Ctrl and Super on macOS, so that the shortcuts are those of Cmd.
    const auto isControlDown = [] {
        const ImGuiIO& io = ImGui::GetIO();
        return io.ConfigMacOSXBehaviors ? io.KeySuper : io.KeyCtrl;
    };
    f.Press(Key::LeftControl);
    f.Frame();
    f.Frame([&] { CHECK(isControlDown()); });
    f.source.Push({.type = InputEventType::FocusLost});
    f.Frame();
    f.Frame([&] {
        CHECK_FALSE(isControlDown());
        CHECK_FALSE(ImGui::IsKeyDown(ImGuiKey_LeftCtrl));
        CHECK_FALSE(ImGui::IsKeyDown(ImGuiKey_LeftSuper));
    });
    CHECK_FALSE(f.input.IsKeyDown(Key::LeftControl));
}

TEST_CASE("ImGui: statistics and debug text do not take the focus, and the bridge does not allocate")
{
    ImGuiFixture f;
    StatsOverlay overlay;
    FrameStats stats;
    stats.gpu.push_back({"GBuffer", 2, 1.5f});
    reality::renderer::CameraProxy camera;
    camera.projection[2][3] = -1.0f;
    camera.projection[3][2] = 0.1f;
    camera.projection[3][3] = 0.0f;
    const auto draw = [&] {
        overlay.Draw(stats, 1.0f / 60.0f);
        DebugText::Draw(camera, {0.0, 0.0, -5.0}, "ahead\nof the camera");
        DebugText::Draw(camera, {0.0, 0.0, 5.0}, "behind");
    };
    for (int i = 0; i < 10; ++i)
    {
        f.Frame(draw);
    }
    CHECK_FALSE(f.session->WantsKeyboard());
    CHECK_FALSE(f.proxy.draws.empty());

    // Both buffers of the source and of the bridge grow.
    for (int i = 0; i < 4; ++i)
    {
        f.MoveMouse(900.0, 500.0);
        f.Frame(draw);
    }
    const std::size_t before = AllocationCounter::GetCount();
    for (int i = 0; i < 30; ++i)
    {
        f.MoveMouse(900.0 + i, 500.0);
        f.Frame(draw);
    }
    CHECK(AllocationCounter::GetCount() == before);
}
