#pragma once

#include <RealityEditor/Import/CookProgress.h>

#include <imgui.h>

namespace reality::editor
{

// A small panel at the bottom right of the viewport while a CookQueue works, as that of the previous editor of the author
// (C) Brayan Rivas. It takes no input.
//
// Threads: the Game Thread, inside a frame of Dear ImGui.
class CookProgressOverlay
{
public:
    CookProgressOverlay() = delete;

    // position and size: of the viewport. Nothing if the queue is idle.
    static void Draw(const CookProgress& progress, ImVec2 position, ImVec2 size);
};

} // namespace reality::editor
