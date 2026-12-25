#pragma once

#include <RealityCore/Platform/PlatformFileLock.h>
#include <RealityCore/Project/ProjectDescriptor.h>
#include <RealityCore/Project/ProjectLayout.h>
#include <RealityEditor/Project/ProjectAccess.h>
#include <RealityEditor/Project/ProjectUserState.h>
#include <RealityEditor/Project/SettingsTextFile.h>
#include <RealityEngine/Transform/LayerRegistry.h>
#include <RealityEngine/Transform/TagNames.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reality::editor
{

// The project that the editor has open, for the whole run: opening another one starts another process. So the CVars that are
// only read at the start, the registries and the device are always those of one project.
//
// It has no assets nor scenes: AssetCatalog, CookQueue and SceneSession take the paths that they need from GetLayout. The
// CVars of the project are of core::ConfigSession.
//
// Ownership: the main function, which creates it before the ConfigSession, as this one needs GetConfigFile, and destroys it
// after the application. Threads: the Game Thread.
class EditorProject
{
public:
    // layout: from ProjectLayout::Find. Creates Library/ and UserSettings/ if they are missing, except in ReadOnly. nullptr,
    // with the reason in error, if Project.rproject is not valid or another editor has the project open.
    static std::unique_ptr<EditorProject> Open(core::ProjectLayout layout, ProjectAccess access, std::string& error);

    EditorProject(const EditorProject&) = delete;
    EditorProject& operator=(const EditorProject&) = delete;

    const core::ProjectLayout& GetLayout() const noexcept { return m_layout; }
    const core::ProjectDescriptor& GetDescriptor() const noexcept { return m_descriptor; }
    bool IsReadOnly() const noexcept { return !m_lock.has_value(); }

    // Not empty: the project was saved by a newer version of the engine than engineVersion, and this is what to ask before
    // going on.
    std::string GetVersionWarning(const std::string& engineVersion) const;

    engine::LayerRegistry& GetLayers() noexcept { return m_layers; }
    engine::TagNames& GetTags() noexcept { return m_tags; }

    ProjectUserState& GetUserState() noexcept { return m_userState; }

    // Each one writes its files atomically, and only if something changed. false, with the reason logged; also in ReadOnly
    // and, for tags and layers, if their file was changed by somebody else.
    [[nodiscard]] bool SaveDescriptor(const core::ProjectDescriptor& descriptor);
    [[nodiscard]] bool SaveTagsAndLayers();
    [[nodiscard]] bool SaveUserState();

    // After somebody else has written them, such as ProjectSettingsDocument: what the files say takes the place of what
    // was in memory, in the same objects.
    void ReloadDescriptor();
    void ReloadLayers();
    void ReloadTags();

private:
    EditorProject(core::ProjectLayout layout, core::ProjectDescriptor descriptor,
                  std::optional<core::PlatformFileLock> lock);

    core::ProjectLayout m_layout;
    core::ProjectDescriptor m_descriptor;
    std::optional<core::PlatformFileLock> m_lock; // UserSettings/Editor.lock. Empty in ReadOnly.
    engine::LayerRegistry m_layers;
    engine::TagNames m_tags;
    ProjectUserState m_userState;
    SettingsTextFile m_layersFile; // As they were read or written last: SaveTagsAndLayers overwrites nothing else.
    SettingsTextFile m_tagsFile;
};

} // namespace reality::editor
