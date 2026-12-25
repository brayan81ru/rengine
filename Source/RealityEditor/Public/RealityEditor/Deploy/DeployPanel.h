#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Deploy/DeployPanelDesc.h>
#include <RealityEditor/Deploy/ProfileUsageScan.h>
#include <RealityEditor/Documents/ISettingsEditor.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace reality::editor
{

class CookPolicyDocument;

// The content of the panel "Deploy":
//
//   Target          What the viewport shows: the platform of the editor or a profile (ProjectUserState::m_cookProfile). It is
//                   of the user, so it is used and saved at once; only what Assets.rcook already has can be chosen.
//   Profiles        The list, with new, duplicate, rename and remove, and the options of the selected one.
//   Asset Defaults  The settings by type, with a tab for every target, for each platform and for each profile, as those of
//                   AssetInspector.
//
//   Export          Of the selected profile: "Export Game" into Builds/<profile>, "Export To..." another folder, the stage
//                   while it runs with "Cancel", and then where it is and "Run" (docs/architecture/export.md).
//
// Renaming and removing a profile that the file already has first say how many assets have settings for it (ProfileUsageScan):
// those settings stay in their .rmeta, without effect until there is a profile with that name. If the chosen target is
// renamed, Apply follows it; if it is removed, Apply goes back to the platform of the editor.
//
// Ownership: the application. Threads: the Game Thread.
class DeployPanel final : public ISettingsEditor
{
public:
    explicit DeployPanel(DeployPanelDesc desc);
    ~DeployPanel() override;

    void Draw(); // The content of its window.

    // After a GameExport: what the section "Export" shows. executable: empty if it failed or was cancelled.
    void SetExported(std::filesystem::path executable, std::string profile);

    std::string_view GetSettingsName() const noexcept override { return "deployment profiles"; }
    bool HasUnappliedChanges() const override;
    bool ApplyChanges() override;
    void DiscardChanges() override;
    void Undo() override;
    void Redo() override;
    void EndFrame() override;

private:
    enum class PendingChange : std::uint8_t
    {
        None,
        Rename,
        Remove,
    };

    void Load();
    void DrawTarget();
    void DrawProfiles();
    void DrawDefaults();
    void DrawExport();
    void RequestChange(PendingChange change, std::string profile); // Starts the scan.
    void ConfirmPendingChange(); // The dialog, when the scan ends.

    DeployPanelDesc m_desc;
    core::TypeRegistry m_types; // Before the document and the scan, which use it.
    std::unique_ptr<CookPolicyDocument> m_document; // Null: m_message says why.
    ProfileUsageScan m_usage;
    PendingChange m_pending = PendingChange::None;
    std::string m_message;
    std::string m_selected; // The profile whose options are shown.
    std::string m_search;
    std::filesystem::path m_exported; // The game of the last export.
    std::string m_exportedProfile;
};

} // namespace reality::editor
