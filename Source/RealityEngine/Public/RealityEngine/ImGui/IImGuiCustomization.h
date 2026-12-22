#pragma once

struct ImGuiIO;
struct ImGuiStyle;

namespace reality::engine
{

// The look that an application gives to the Dear ImGui of its ImGuiSession: fonts, style and options. Without one, the
// session has the dark style and the font of Dear ImGui.
//
// Ownership: the application. It must outlive the session, which is the only one that calls it.
// Threads: the Game Thread.
class IImGuiCustomization
{
public:
    virtual ~IImGuiCustomization() = default;

    // Once, from ImGuiSession::Create. It may add fonts, the first being the default one, and change ConfigFlags and the
    // Config* members, docking included. It must not change what is of the backend (Backend*, the display, the texture of
    // the fonts), read or write files (IniFilename stays null) nor enable the viewports of Dear ImGui: there is only one
    // window.
    virtual void Setup(ImGuiIO& io) = 0;

    // Asked by every BeginFrame. true makes it call ApplyStyle before the frame starts.
    virtual bool IsStyleOutdated() = 0;

    // Fills style, which has the default values of Dear ImGui, with scale already applied to its sizes and set in
    // FontScaleMain. Called by Create, when the scale changes, and after IsStyleOutdated.
    virtual void ApplyStyle(ImGuiStyle& style, float scale) = 0;
};

} // namespace reality::engine
