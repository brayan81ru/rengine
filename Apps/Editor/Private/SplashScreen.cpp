#include "SplashScreen.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <algorithm>
#include <cstdio>

namespace reality::editorapp
{
namespace
{

core::CVar<bool> CVarEnabled("sys.Editor.Splash.Enabled", true, "Shows the loading splash at start.");
core::CVar<float> CVarMinSeconds("sys.Editor.Splash.MinSeconds", 1.0f, "Least time that the splash is seen.");
core::CVar<std::int32_t> CVarWarmupFrames("sys.Editor.Splash.WarmupFrames", 20,
                                          "Frames drawn behind the splash once the scene is open.");

// The artwork is made at this size; every measure scales with it.
constexpr float kWidth = 1008.0f;
constexpr float kHeight = 567.0f;
constexpr float kOpeningShare = 0.6f; // Of the progress, until the scene is open.

} // namespace

SplashScreen::SplashScreen(bool isEnabled, bool isHeld) noexcept
    : m_isActive(isHeld || (isEnabled && CVarEnabled.Get()))
    , m_isHeld(isHeld)
{
}

void SplashScreen::Update(float seconds, bool isSceneReady) noexcept
{
    if (!m_isActive)
    {
        return;
    }
    m_seconds += seconds;
    m_isSceneReady = isSceneReady;
    m_frames += isSceneReady ? 1 : 0;
    m_isActive = m_isHeld || !isSceneReady || m_frames < CVarWarmupFrames.Get() || m_seconds < CVarMinSeconds.Get();
}

float SplashScreen::GetProgress() const noexcept
{
    if (!m_isSceneReady)
    {
        return kOpeningShare * 0.5f;
    }
    const float warmup = static_cast<float>(m_frames) / static_cast<float>(std::max(CVarWarmupFrames.Get(), 1));
    return kOpeningShare + (1.0f - kOpeningShare) * std::min(warmup, 1.0f);
}

void SplashScreen::Draw(const BrandingAssets* branding, const char* project, const char* step) const
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.Pos);
    ImGui::SetNextWindowSize(viewport.Size);
    ImGui::SetNextWindowFocus();
    ImGui::PushStyleColor(ImGuiCol_WindowBg, palette.windowBg);
    ImGui::Begin("###Splash", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                     | ImGuiWindowFlags_NoDocking);
    ImGui::PopStyleColor();

    const float unit = std::min({1.0f * editorui::EditorTheme::Get().GetScale(), viewport.Size.x / kWidth,
                                 viewport.Size.y / kHeight});
    const ImVec2 size(kWidth * unit, kHeight * unit);
    const ImVec2 origin(viewport.Pos.x + (viewport.Size.x - size.x) * 0.5f,
                        viewport.Pos.y + (viewport.Size.y - size.y) * 0.5f);
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(origin, end, ImGui::GetColorU32(palette.panelBg));
    if (branding != nullptr && branding->GetSplash().id != 0)
    {
        drawList.AddImage(branding->GetSplash().id, origin, end);
    }
    ImFont* font = ImGui::GetFont();
    const auto text = [&](float x, float y, float pixels, const ImVec4& color, const char* value) {
        drawList.AddText(font, pixels * unit, ImVec2(origin.x + x * unit, origin.y + y * unit),
                         ImGui::GetColorU32(color), value);
    };
    const float progress = GetProgress();
    char status[64];
    std::snprintf(status, sizeof(status), "%.0f%% - %s", static_cast<double>(progress * 100.0f),
                  step != nullptr   ? step
                  : m_isSceneReady ? "Preparing the view"
                                   : "Opening the scene");
    text(16.0f, 475.0f, 21.0f, ImVec4(1.0f, 1.0f, 1.0f, 1.0f), project);
    text(16.0f, 505.0f, 16.0f, palette.textMuted, "Reality Engine " REALITY_EDITOR_VERSION);
    text(16.0f, 530.0f, 16.0f, palette.accent, status);
    constexpr const char* kCopyright = "Copyright \xC2\xA9 Brayan Rivas. All rights reserved.";
    const float width = font->CalcTextSizeA(14.0f * unit, FLT_MAX, 0.0f, kCopyright).x;
    drawList.AddText(font, 14.0f * unit, ImVec2(end.x - 14.0f * unit - width, origin.y + 533.0f * unit),
                     ImGui::GetColorU32(palette.textMuted), kCopyright);
    // The progress fills the separator of the artwork.
    drawList.AddRectFilled(ImVec2(origin.x, origin.y + 460.5f * unit),
                           ImVec2(origin.x + size.x * progress, origin.y + 463.0f * unit),
                           ImGui::GetColorU32(palette.accent));
    drawList.AddRect(origin, end, ImGui::GetColorU32(palette.borderStrong));
    ImGui::End();
}

} // namespace reality::editorapp
