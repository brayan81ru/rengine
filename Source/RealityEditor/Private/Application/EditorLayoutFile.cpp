#include <RealityEditor/Application/EditorLayoutFile.h>

#include "../EditorLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditorUI/Panels/PanelHost.h>

#include <system_error>
#include <utility>

namespace reality::editor
{

EditorLayoutFile::EditorLayoutFile(editorui::PanelHost& panels, std::filesystem::path file)
    : m_panels(panels)
    , m_file(std::move(file))
{
}

void EditorLayoutFile::Load()
{
    std::error_code error;
    if (m_file.empty() || !std::filesystem::exists(m_file, error))
    {
        return;
    }
    const auto text = core::FileSystem::ReadText(m_file);
    if (!text || !m_panels.LoadLayout(*text))
    {
        REALITY_LOG(LogEditor, Warning, "The layout of {} is ignored: it cannot be read or is of another version",
                    core::Paths::ToUtf8(m_file).value_or("?"));
    }
}

void EditorLayoutFile::Update()
{
    if (!m_panels.ConsumeLayoutChanged() || m_file.empty())
    {
        return;
    }
    if (!core::FileSystem::CreateDirectories(m_file.parent_path())
        || !core::FileSystem::WriteText(m_file, m_panels.SaveLayout()))
    {
        REALITY_LOG(LogEditor, Warning, "Cannot save the layout to {}", core::Paths::ToUtf8(m_file).value_or("?"));
    }
}

} // namespace reality::editor
