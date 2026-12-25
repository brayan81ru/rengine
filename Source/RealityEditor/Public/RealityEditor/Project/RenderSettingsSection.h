#pragma once

#include <string>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::rhi
{
struct DeviceCaps;
}

namespace reality::editor
{

class ProjectSettingsDocument;
class PropertyHandle;
struct InspectorContext;
struct RenderSetting;

// The section "Rendering" of ProjectSettingsPanel: the quality profile and RenderSettingGroups, over ProjectPropertySource. As
// everything in that panel it edits the Project layer, is used by the editor and by the game after Apply, and has undo.
//
// The profile is sys.Scalability.Profile in the Project layer: the one with which the game starts for a player who has not
// chosen. ScalabilityController::SetProfile is not used, because it writes that of the user.
//
// The CVars that the profile decides are in a stronger layer than the project, so its value would never be used: their rows
// show the one of the profile, read only, with its name. A project changes them with its own ProjectSettings/Scalability.ini.
//
// Under a row, in the muted text of the panel: what this machine lacks (RenderCapabilities), what needs a restart, and the
// layer that hides the value (IPropertyOverrides::GetLimit).
//
// Ownership: ProjectSettingsPanel. Everything given must outlive it. Threads: the Game Thread, in a frame of Dear ImGui.
class RenderSettingsSection
{
public:
    // caps: null without a device, as in the tests: then nothing is said to be missing.
    RenderSettingsSection(const core::CVarRegistry& cvars, const rhi::DeviceCaps* caps) noexcept
        : m_cvars(cvars)
        , m_caps(caps)
    {
    }

    RenderSettingsSection(const RenderSettingsSection&) = delete;
    RenderSettingsSection& operator=(const RenderSettingsSection&) = delete;

    // context: with the overrides of the source of document.
    void Draw(const InspectorContext& context, ProjectSettingsDocument& document);

private:
    void DrawProfile(const InspectorContext& context, ProjectSettingsDocument& document);
    void DrawSetting(const InspectorContext& context, const PropertyHandle& property, const RenderSetting& setting);

    const core::CVarRegistry& m_cvars;
    const rhi::DeviceCaps* m_caps;
    std::string m_search; // Of this section, over the names, the labels and the help.
};

} // namespace reality::editor
