#pragma once

#include "BrandingAssets.h"

#include <cstdint>

namespace reality::editorapp
{

// The loading splash of the previous editor, inside of the window of the editor: its artwork with the progress, over
// everything, until the scene is open and has been drawn some frames.
//
// CVars:
// - sys.Editor.Splash.Enabled: defaults to true.
// - sys.Editor.Splash.MinSeconds: it is not seen for less, so that it does not flash. Defaults to 1.
// - sys.Editor.Splash.WarmupFrames: drawn behind it after the scene is open, while textures and lighting arrive.
//   Defaults to 20.
//
// Threads: the Game Thread.
class SplashScreen
{
public:
    // isHeld: never finishes, to take a picture of it.
    SplashScreen(bool isEnabled, bool isHeld) noexcept;

    // Once per frame. isSceneReady: there is nothing left to open.
    void Update(float seconds, bool isSceneReady) noexcept;

    bool IsActive() const noexcept { return m_isActive; }

    // Between the frames of Dear ImGui, after everything else. branding may be null.
    // step: what is being done, instead of the progress of opening the scene. May be null.
    void Draw(const BrandingAssets* branding, const char* project, const char* step = nullptr) const;

private:
    float GetProgress() const noexcept;

    bool m_isActive = true;
    bool m_isHeld = false;
    bool m_isSceneReady = false;
    float m_seconds = 0.0f;
    std::int32_t m_frames = 0; // Since the scene is ready.
};

} // namespace reality::editorapp
