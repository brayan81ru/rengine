#include <RealityEditor/Documents/SceneDocumentCommands.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Documents/SceneRecovery.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Toasts/ToastManager.h>

#include <string>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr const char* kExtension = ".rscene";

// What the user typed, with the extension. Empty if it is not a path.
std::filesystem::path ToSceneFile(const std::string& text)
{
    std::filesystem::path file = core::Paths::FromUtf8(text).value_or(std::filesystem::path());
    if (!file.empty() && file.extension() != kExtension)
    {
        file += kExtension;
    }
    return file;
}

} // namespace

SceneDocumentCommands::SceneDocumentCommands(SceneDocument& document, SceneRecovery& recovery,
                                             editorui::DialogManager& dialogs, editorui::ToastManager& toasts) noexcept
    : m_document(document)
    , m_recovery(recovery)
    , m_dialogs(dialogs)
    , m_toasts(toasts)
{
}

void SceneDocumentCommands::Add(editorui::CommandRegistry& commands)
{
    using editorui::Icon;
    commands.Add({.id = "scene.new",
                  .label = "New Scene...",
                  .icon = Icon::File,
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_N,
                  .execute = [this] { ConfirmChanges([this] { m_document.GetSession().New(); }); }});
    commands.Add({.id = "scene.open",
                  .label = "Open Scene...",
                  .icon = Icon::Folder,
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_O,
                  .execute = [this] {
                      ConfirmChanges([this] {
                          if (m_openPicker)
                          {
                              m_openPicker();
                              return;
                          }
                          m_dialogs.ShowPrompt(
                              {.title = "Open Scene", .label = "File (.rscene)", .confirmLabel = "Open"},
                              [this](const std::string& value) {
                                  if (const auto file = core::Paths::FromUtf8(value))
                                  {
                                      m_document.GetSession().Open(*file);
                                  }
                              });
                      });
                  }});
    commands.Add({.id = "scene.save",
                  .label = "Save Scene",
                  .icon = Icon::Save,
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_S,
                  .execute = [this] { Save(); },
                  .isEnabled = [this] { return m_document.CanSave(); }});
    commands.Add({.id = "scene.saveAs",
                  .label = "Save Scene As...",
                  .shortcut = ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S,
                  .execute = [this] { SaveAs(); },
                  .isEnabled = [this] { return m_document.CanSave(); }});
    commands.Add({.id = "scene.reload",
                  .label = "Reload Scene",
                  .icon = Icon::Refresh,
                  .execute =
                      [this] {
                          ConfirmChanges([this] {
                              SceneSession& session = m_document.GetSession();
                              session.Open(std::filesystem::path(session.GetFile()));
                          });
                      },
                  .isEnabled = [this] { return m_document.HasFile(); }});
}

void SceneDocumentCommands::ConfirmChanges(std::function<void()> action)
{
    if (!m_document.IsModified())
    {
        action();
        return;
    }
    const std::string message =
        "The scene '" + m_document.GetSession().GetName() + "' has unsaved changes. Save them first?";
    m_dialogs.ShowConfirm(
        {.title = "Unsaved Scene Changes",
         .message = message,
         .confirmLabel = "Save",
         .alternativeLabel = "Don't Save"},
        [this, action] { Save(action); }, {},
        [this, action] {
            m_recovery.Discard();
            action();
        });
}

void SceneDocumentCommands::Save(std::function<void()> onSaved)
{
    if (!m_document.HasFile())
    {
        SaveAs(std::move(onSaved));
        return;
    }
    SaveTo(m_document.GetSession().GetFile(), onSaved);
}

void SceneDocumentCommands::SaveAs(std::function<void()> onSaved)
{
    std::filesystem::path initial = m_document.GetSession().GetFile();
    if (initial.empty())
    {
        std::error_code error;
        initial = m_saveFolder.empty()
            ? std::filesystem::absolute(m_document.GetSession().GetName() + kExtension, error)
            : m_saveFolder / (m_document.GetSession().GetName() + kExtension);
    }
    m_dialogs.ShowPrompt(
        {.title = "Save Scene As",
         .label = "File (.rscene)",
         .value = core::Paths::ToUtf8(initial).value_or(std::string()),
         .confirmLabel = "Save",
         .validate =
             [](const std::string& value) {
                 const std::filesystem::path file = ToSceneFile(value);
                 if (file.stem().empty())
                 {
                     return std::string("Write the name of the file.");
                 }
                 std::error_code error;
                 const std::filesystem::path folder = std::filesystem::absolute(file, error).parent_path();
                 return std::filesystem::is_directory(folder, error) ? std::string()
                                                                     : std::string("The folder does not exist.");
             }},
        [this, onSaved = std::move(onSaved)](const std::string& value) {
            const std::filesystem::path file = ToSceneFile(value);
            std::error_code error;
            if (!std::filesystem::exists(file, error)
                || std::filesystem::equivalent(file, m_document.GetSession().GetFile(), error))
            {
                SaveTo(file, onSaved);
                return;
            }
            m_dialogs.ShowConfirm({.title = "Save Scene As",
                                   .message = "The file already exists. Replace it?",
                                   .confirmLabel = "Replace",
                                   .isDestructive = true},
                                  [this, file, onSaved] { SaveTo(file, onSaved); });
        });
}

void SceneDocumentCommands::SaveTo(const std::filesystem::path& file, const std::function<void()>& onSaved)
{
    // file may be the one of the session, which changes.
    const std::filesystem::path target = file;
    const std::string error = m_document.Save(target);
    if (!error.empty())
    {
        m_toasts.Show(editorui::MessageSeverity::Error, "Scene could not be saved", error);
        m_dialogs.ShowMessage("Save Failed", error, editorui::MessageSeverity::Error);
        return;
    }
    m_recovery.Discard();
    m_toasts.Show(editorui::MessageSeverity::Success, "Scene saved",
                  core::Paths::ToUtf8(m_document.GetSession().GetFile()).value_or(std::string()));
    if (onSaved)
    {
        onSaved();
    }
}

void SceneDocumentCommands::OfferRecovery(std::function<void()> startScene)
{
    const std::optional<SceneRecovery::Copy> copy = m_recovery.Find();
    if (!copy)
    {
        startScene();
        return;
    }
    const std::string name =
        copy->original.empty() ? std::string("Untitled") : core::Paths::ToUtf8(copy->original).value_or("?");
    m_dialogs.ShowConfirm(
        {.title = "Recover Scene",
         .message = "The editor did not close well. There is a copy of the unsaved changes of " + name + ".",
         .confirmLabel = "Recover",
         .alternativeLabel = "Discard"},
        [this, copy = *copy] { m_document.GetSession().OpenRecovery(copy.file, copy.original); },
        // Cancel: the copy stays until there is something newer to copy.
        startScene,
        [this, startScene] {
            m_recovery.Discard();
            startScene();
        });
}

} // namespace reality::editor
