#pragma once

#include <filesystem>

namespace reality::editorui
{
class PanelHost;
}

namespace reality::editor
{

// Keeps the layout of the panels in a file of the user. A failure is logged and never stops the editor.
//
// Ownership: the application. The PanelHost must outlive it. Threads: the Game Thread. It writes little and rarely.
class EditorLayoutFile
{
public:
    // file: empty to neither read nor write.
    EditorLayoutFile(editorui::PanelHost& panels, std::filesystem::path file);

    EditorLayoutFile(const EditorLayoutFile&) = delete;
    EditorLayoutFile& operator=(const EditorLayoutFile&) = delete;

    // Once, after adding the panels. Without a file, or with one of another version, the default layout stays.
    void Load();

    // Once per frame, not during PanelHost::Draw: writes if the layout has changed.
    void Update();

private:
    editorui::PanelHost& m_panels;
    std::filesystem::path m_file;
};

} // namespace reality::editor
