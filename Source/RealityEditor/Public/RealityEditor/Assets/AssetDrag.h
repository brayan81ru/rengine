#pragma once

namespace reality::editor
{

class AssetCatalog;
class AssetThumbnails;
struct AssetDragPayload;

// What the user sees while something is dragged from the browser: a preview next to the cursor, with its image, its name
// and what dropping it here would do, and the mark of the target under it. Every target of assets goes through it.
//
//   if (ImGui::BeginDragDropTarget())
//   {
//       if (const AssetDragPayload* asset = AssetDrag::Get())
//       {
//           if (!fits) { AssetDrag::Reject("This field takes a Material"); }
//           else if (AssetDrag::Accept("Assign")) { value = asset->m_id; }
//       }
//       ImGui::EndDragDropTarget();
//   }
//
// Threads: the Game Thread, during a frame of Dear ImGui.
class AssetDrag
{
public:
    // Of the folders that the browser drags. Its data: the path, with its zero.
    static constexpr const char* kFolderPayload = "REALITY_ASSET_FOLDERS";

    AssetDrag() = delete;

    static const AssetDragPayload* Get() noexcept; // The asset being dragged, or nullptr.

    // Inside of the drop target of an item. Marks it as valid and says hint in the preview; true when it is dropped.
    // isOverImage: the mark goes over what the item draws afterwards, as in a viewport. payload: of Dear ImGui.
    static bool Accept(const char* hint, bool isOverImage = false, const char* payload = nullptr);
    // Marks the item as not allowed and says why.
    static void Reject(const char* reason, bool isOverImage = false);

    // Once per frame, after every target.
    static void DrawPreview(const AssetCatalog& catalog, AssetThumbnails* thumbnails);
};

} // namespace reality::editor
