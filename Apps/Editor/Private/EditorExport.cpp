// EditorApplication: the export of the game from the panel Deploy.
#include "EditorApplication.h"

#include "EditorLog.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformFileDialog.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Deploy/DeployPanel.h>
#include <RealityEditor/Deploy/GameExport.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Documents/SceneDocumentCommands.h>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace reality::editorapp
{
namespace
{

core::CVar<std::int32_t> CVarExportTimeout("sys.Editor.Export.TimeoutSeconds", 3600,
                                           "Longest export of the game before it is stopped.");

constexpr std::size_t kShownErrors = 8;

} // namespace

std::unique_ptr<editor::GameExport> EditorApplication::MakeExport() const
{
    // The queue of the cooker is only there with an AssetCooker next to the editor and a project that may be written.
    if (!m_cook || m_project->IsReadOnly())
    {
        return nullptr;
    }
    editor::GameExportDesc desc;
    desc.m_cooker = m_cook->GetDesc().m_cooker;
    desc.m_project = m_project->GetLayout().GetRoot();
    desc.m_library = m_project->GetLayout().GetLibraryDirectory();
    desc.m_timeout = std::chrono::seconds(std::max(CVarExportTimeout.Get(), 1));
    return std::make_unique<editor::GameExport>(std::move(desc));
}

void EditorApplication::RequestExport(std::string profile, std::filesystem::path output)
{
    // What is on disk is what is exported.
    ConfirmSettings([this, profile = std::move(profile), output = std::move(output)] {
        const auto start = [this, profile, output] { m_pendingExport.emplace(profile, output); };
        m_documentCommands ? m_documentCommands->ConfirmChanges(start) : start();
    });
}

void EditorApplication::ChooseExportFolder(std::string profile)
{
    m_pendingDialog = [this, profile = std::move(profile)] {
        const char* const title = "Export To";
        const auto chosen = core::PlatformFileDialog::OpenFolders(title);
        if (chosen)
        {
            if (!chosen->empty())
            {
                RequestExport(profile, chosen->front());
            }
            return;
        }
        // Without a dialog of the system, the path is written.
        m_shell->GetDialogs().ShowPrompt({.title = title, .label = "Folder"}, [this, profile](const std::string& path) {
            if (auto folder = core::Paths::FromUtf8(path); folder && !folder->empty())
            {
                RequestExport(profile, std::move(*folder));
            }
        });
    };
}

void EditorApplication::UpdateExport()
{
    if (!m_export)
    {
        return;
    }
    if (m_pendingExport && !m_export->IsBusy() && !m_cook->IsBusy())
    {
        auto [profile, output] = std::move(*m_pendingExport);
        m_pendingExport.reset();
        m_deploy->SetExported({}, {});
        m_export->Start(std::move(profile), std::move(output));
    }
    const std::optional<editor::GameExportResult> result = m_export->Update();
    if (!result)
    {
        return;
    }
    for (const std::string& warning : result->m_warnings)
    {
        REALITY_LOG(LogEditorApp, Warning, "Export: {}", warning);
    }
    if (result->m_isCancelled)
    {
        m_shell->GetToasts().Show(editorui::MessageSeverity::Info, "Export cancelled", result->m_profile);
        return;
    }
    if (!result->m_errors.empty())
    {
        std::string text;
        for (std::size_t i = 0; i < result->m_errors.size(); ++i)
        {
            REALITY_LOG(LogEditorApp, Error, "Export failed: {}", result->m_errors[i]);
            if (i < kShownErrors)
            {
                text += result->m_errors[i] + "\n";
            }
        }
        text += "\nThe previous export stays as it was. The console has the whole report.";
        m_shell->GetDialogs().ShowMessage("Export failed", text, editorui::MessageSeverity::Error);
        return;
    }
    const std::string path = core::Paths::ToUtf8(result->m_executable).value_or("?");
    REALITY_LOG(LogEditorApp, Info, "Exported {}", path);
    m_deploy->SetExported(result->m_executable, result->m_profile);
    m_shell->GetToasts().Show(editorui::MessageSeverity::Success, "Game exported", path);
}

} // namespace reality::editorapp
