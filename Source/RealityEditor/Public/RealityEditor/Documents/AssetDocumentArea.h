#pragma once

#include <RealityEditor/Viewport/ViewportLayout.h>

namespace reality::editor
{

// What an IAssetDocument receives to draw itself in the central area. Valid only during the call.
struct AssetDocumentArea
{
    ViewportLayout::Rect m_rect{}; // Below the tabs and the actions of AssetDocumentHost. Screen of Dear ImGui.
    float m_seconds = 0.0f;
    bool m_isResizing = false; // PanelHost::IsResizing.
    bool m_isInputBlocked = false; // A dialog is open.
};

} // namespace reality::editor
