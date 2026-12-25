#pragma once

#include <RealityCore/CVar/CVarValue.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Project/ProjectPropertySource.h>
#include <RealityEditor/Project/ProjectSettingsData.h>
#include <RealityEditor/Project/SettingsTextFile.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

class EditorProject;

// The settings of the open project while they are edited: Project.rproject, Engine.ini, Layers.ini and Tags.txt. Like
// AssetMetaDocument, nothing is written nor used until Apply, and it has its own undo.
//
// Each file is written only if something of it changed, and keeps its comments and whatever this does not know: in
// Engine.ini, only the lines of the CVars that changed (core::IniDocument).
//
// Ownership: ProjectSettingsPanel. The project and the registry must outlive it. Threads: the Game Thread.
class ProjectSettingsDocument
{
public:
    // Reads the four files. nullptr, with the reasons in errors, if one exists and cannot be read.
    static std::unique_ptr<ProjectSettingsDocument> Open(EditorProject& project, core::CVarRegistry& cvars,
                                                         std::vector<std::string>& errors);

    ProjectSettingsDocument(const ProjectSettingsDocument&) = delete;
    ProjectSettingsDocument& operator=(const ProjectSettingsDocument&) = delete;

    const ProjectSettingsData& GetData() const noexcept { return m_data; }
    ProjectPropertySource& GetSource() noexcept { return m_source; }
    PropertyEditSession& GetSession() noexcept { return m_session; }
    UndoHistory& GetHistory() noexcept { return m_history; }

    // Each one is a step of undo. false, and nothing changes, if there is nothing to do.
    //
    // Entities store the hash of a tag: one that is removed stays in them, without its name. That is why there is no rename.
    bool AddTag(std::string_view name); // Also false if it is empty or has a line break.
    bool RemoveTag(std::string_view name);

    // Overrides a CVar and gives it a value in one step; empty: inherits again. For fields that are not a row of the
    // inspector, such as the startup scene. false too if there is no such CVar or the value is not of its type.
    bool SetCVar(std::string_view name, const std::optional<core::CVarValue>& value);

    bool IsModified() const { return m_data != m_saved; }

    bool HasChangedOnDisk() const; // Some of the four files. Blocks on the disk.

    // Checks first that no file with changes was changed in the disk: then nothing is written, with the reason in errors.
    // Afterwards writes each one; those that fail stay modified. What was written is used at once: the names in the
    // registries of EditorProject, the CVars in the Project layer.
    //
    // Tags that the inspector of the scene added meanwhile to EditorProject stay. false if there are errors.
    bool Apply(std::vector<std::string>& errors);

private:
    ProjectSettingsDocument(EditorProject& project, core::CVarRegistry& cvars);

    EditorProject& m_project;
    core::CVarRegistry& m_cvars;
    SettingsTextFile m_projectFile;
    SettingsTextFile m_configFile;
    SettingsTextFile m_layersFile;
    SettingsTextFile m_tagsFile;
    ProjectSettingsData m_data;
    ProjectSettingsData m_saved; // As it is in the disk.
    UndoHistory m_history; // Its commands use m_data and m_source.
    PropertyEditSession m_session{m_history};
    ProjectPropertySource m_source;
};

} // namespace reality::editor
