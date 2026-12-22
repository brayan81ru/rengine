#pragma once

namespace reality::core
{
class ICursor;
}

namespace reality::engine
{

class IImGuiCustomization;

// See ImGuiSession::Create. What it points to must outlive the session.
struct ImGuiSessionDesc
{
    IImGuiCustomization* customization = nullptr;

    // Receives the shape that Dear ImGui asks for, in every EndFrame, while the mouse is for Dear ImGui; and an Arrow when
    // it stops being so. nullptr: the shape of the cursor does not change.
    core::ICursor* cursor = nullptr;
};

} // namespace reality::engine
