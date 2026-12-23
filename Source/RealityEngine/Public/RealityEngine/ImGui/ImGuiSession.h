#pragma once

#include <memory>

namespace reality::core
{
class IClipboard;
class IInputSource;
}

namespace reality::renderer
{
struct ImGuiProxy;
}

namespace reality::engine
{

class ImGuiImages;
struct ImGuiFrameDesc;
struct ImGuiSessionDesc;

// Dear ImGui for tools: statistics, debug text, the console and the editor. The interface of a game uses
// renderer::UiProxy instead. It is the backend of platform and the bridge to the Render Thread, which never sees Dear
// ImGui: renderer::ImGuiRenderer draws the copy.
//
//   auto imgui = ImGuiSession::Create(windowSystem.GetInputSource(), windowSystem.GetClipboard());
//   core::InputSystem input(imgui ? imgui->GetInputSource() : windowSystem.GetInputSource());
//
//   const RenderFrame frame = renderThread.BeginFrame();
//   windowSystem.PollEvents();
//   input.Update();                                // Dear ImGui receives its events here.
//   imgui->BeginFrame({windowSize, framebufferSize, seconds});
//   consoleView.Draw();
//   CVarRegistry::Get().DispatchChanges();
//   ... the game, SceneExtractor::Extract ...
//   statsOverlay.Draw(stats);
//   imgui->EndFrame(proxies.Write(frame).imgui);
//
// Between BeginFrame and EndFrame, any code of the Game Thread may use <imgui.h>. Only RealityEngine and the
// applications may include it. Draw callbacks do not cross to the other thread: they are left out, and logged once. So
// are the images whose ImTextureID came neither from Dear ImGui nor from GetImages.
//
// Input: Dear ImGui sees everything first, and GetInputSource gives the rest to the game. What Dear ImGui wants comes
// from its last BeginFrame:
// - It wants the keyboard while one of its windows has the focus, and the mouse while it is over one, or was pressed on
//   one. A click outside gives the focus back to the game.
// - The game then receives no new presses, text nor wheel, and the mouse moves without delta (MouseWarped). It always
//   receives the release of what it saw pressed, and only that.
// - While the cursor is captured, everything is for the game, and Dear ImGui only receives releases.
// - Gamepads are always for the game.
// Keys are the physical ones of core::Key, so in layouts other than QWERTY shortcuts such as Ctrl+A are where the US
// keyboard has them. The shape of the cursor only changes with ImGuiSessionDesc::cursor.
//
// Its font is the one embedded in Dear ImGui, unless ImGuiSessionDesc::customization gives others: nothing is read from
// disk, nor written (there is no imgui.ini). Dear ImGui never opens windows of the system.
//
// CVars:
// - sys.ImGui.Enabled: read by Create. StartupOnly and DevelopmentOnly. Defaults to true, and to false in Shipping,
//   where the project may enable it in its .ini.
// - sys.ImGui.Scale: of the text and the sizes. Read by every BeginFrame. Defaults to 1. Its product with
//   ImGuiFrameDesc::contentScale is limited to [0.5, 4].
//
// Ownership: the application; at most one at a time (asserted), because Dear ImGui has one current context for the
// process.
// Lifetime: the source and the clipboard must outlive it, and it must outlive the InputSystem that uses GetInputSource.
// It may be destroyed before the ImGuiRenderer: they share nothing.
// Threads: the Game Thread.
class ImGuiSession
{
public:
    // nullptr if sys.ImGui.Enabled is false. The application then goes on without it, and gives an empty ImGuiProxy.
    static std::unique_ptr<ImGuiSession> Create(core::IInputSource& source, core::IClipboard& clipboard);

    // The same with a look of its own and the shape of the cursor, for the editor (Ticket E.2).
    static std::unique_ptr<ImGuiSession> Create(core::IInputSource& source, core::IClipboard& clipboard,
                                                const ImGuiSessionDesc& desc);
    ~ImGuiSession();

    ImGuiSession(const ImGuiSession&) = delete;
    ImGuiSession& operator=(const ImGuiSession&) = delete;

    // For the InputSystem of the game, the only consumer of source.
    core::IInputSource& GetInputSource() noexcept;

    // The ids of the textures of the engine: the viewport of a scene, an asset.
    ImGuiImages& GetImages() noexcept;

    // Once per frame, after InputSystem::Update.
    void BeginFrame(const ImGuiFrameDesc& desc);

    // Replaces all of proxy. Exactly once for each BeginFrame, and for each frame of the RenderThread, because the
    // changes of the textures are given only once.
    void EndFrame(renderer::ImGuiProxy& proxy);

    // Of the last BeginFrame. GetInputSource already applies them: only for what does not go through it.
    bool WantsKeyboard() const noexcept;
    bool WantsMouse() const noexcept;

private:
    struct Impl;
    explicit ImGuiSession(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::engine
