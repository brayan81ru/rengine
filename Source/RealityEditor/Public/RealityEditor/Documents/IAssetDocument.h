#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEditor/Documents/ISettingsEditor.h>
#include <RealityEditor/Preview/PreviewFrame.h>

namespace reality::editor
{

struct AssetDocumentArea;

// An asset open in a tab of the central area: the material, texture and mesh editors, and later the graphs. AssetDocumentHost
// owns it, draws its tab and its actions, and asks before closing it.
//
// From ISettingsEditor: ApplyChanges is Save, which writes the source and has it cooked; until then what changes is only
// seen in the preview. The documents that are open are asked about like the panels of settings.
//
// Threads: the Game Thread.
class IAssetDocument : public ISettingsEditor
{
public:
    // Stable while it is open, also if the source is moved.
    virtual core::AssetId GetAsset() const noexcept = 0;

    // Inside the window of the central area. Only of the active document, once per frame.
    virtual void Draw(const AssetDocumentArea& area) = 0;

    // The content of the details panel of its tab, beside the preview. Only of the active document, after Draw.
    virtual void DrawDetails() = 0;

    // Draw takes the whole tab, without the details, such as the focus mode of a graph.
    virtual bool IsFocused() const noexcept { return false; }

    // Of the last Draw.
    virtual PreviewFrame GetPreviewFrame() const = 0;

    // What it gives to the renderer in place of cooked assets, such as a material that is edited, which every world of
    // the frame then shows: no thumbnail is made meanwhile.
    virtual bool HasDrafts() const noexcept { return false; }

    // The assets have been cooked again, or the catalog has changed. What was read of cooked files is read again; what the
    // user has not saved stays.
    virtual void OnAssetsChanged() = 0;
};

} // namespace reality::editor
