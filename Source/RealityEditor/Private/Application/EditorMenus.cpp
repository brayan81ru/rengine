#include <RealityEditor/Application/EditorMenus.h>

#include <RealityEditor/Application/CreateMenu.h>
#include <RealityEditor/Application/EditorShell.h>

namespace reality::editor
{
namespace
{

struct Entry
{
    const char* menu;
    const char* id; // Empty: a separator.
    const char* label;
    ImGuiKeyChord shortcut = ImGuiKey_None;
};

constexpr Entry kEntries[] = {
    {"File", "project.new", "New Project..."},
    {"File", "project.open", "Open Project..."},
    {"File", "", ""},
    {"File", "scene.new", "New Scene..."},
    {"File", "scene.open", "Open Scene..."},
    {"File", "scene.save", "Save Scene", ImGuiMod_Ctrl | ImGuiKey_S},
    {"File", "scene.saveAs", "Save Scene As...", ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S},
    {"File", "project.save", "Save Project"},
    {"File", "scene.reload", "Reload Scene"},
    {"File", "", ""},
    {"File", "asset.import", "Import Asset..."},
    {"File", "asset.importFolder", "Import Folder..."},
    {"File", "", ""},
    {"File", "project.deploy", "Build & Deploy"},
    {"Edit", "edit.undo", "Undo", ImGuiMod_Ctrl | ImGuiKey_Z},
    {"Edit", "edit.redo", "Redo", ImGuiMod_Ctrl | ImGuiKey_Y},
    {"Edit", "", ""},
    {"Edit", "edit.rename", "Rename Entity", ImGuiKey_F2},
    {"Edit", "edit.duplicate", "Duplicate Entities", ImGuiMod_Ctrl | ImGuiKey_D},
    {"Edit", "edit.delete", "Delete Entities", ImGuiKey_Delete},
    {"Edit", "", ""},
    {"Edit", "view.reset", "Reset Camera"},
    {"Edit", "edit.preferences", "Preferences"},
    {"Edit", "project.settings", "Project Settings"},
    {"Create", "create.empty", "Empty"},
    {"Create", "create.cube", "Cube"},
    {"Create", "create.sphere", "Sphere"},
    {"Create", "create.plane", "Plane"},
    {"Create", "create.capsule", "Capsule"},
    {"Create", "", ""},
    {"Create", "create.camera", "Camera"},
    {"Create", "create.directionalLight", "Directional Light"},
    {"Create", "create.pointLight", "Point Light"},
    {"Create", "create.spotLight", "Spot Light"},
    {"Create", "create.rectLight", "Rect Light"},
    {"Playback", "playback.play", "Play", ImGuiKey_F5},
    {"Playback", "playback.pause", "Pause", ImGuiKey_F6},
    {"Playback", "playback.stop", "Stop", ImGuiMod_Shift | ImGuiKey_F5},
};

} // namespace

void EditorMenus::Add(EditorShell& shell)
{
    editorui::CommandRegistry& commands = shell.GetCommands();
    for (const Entry& entry : kEntries)
    {
        if (entry.id[0] == '\0')
        {
            shell.GetMenuBar().AddSeparator(entry.menu);
            continue;
        }
        if (commands.Find(entry.id) == nullptr)
        {
            commands.Add({.id = entry.id,
                          .label = entry.label,
                          .shortcut = entry.shortcut,
                          .execute = [] {},
                          .isEnabled = [] { return false; }});
        }
        if (const std::optional<EntityTemplate> light = CreateMenu::FindLight(entry.id))
        {
            shell.GetMenuBar().AddCustom(entry.menu,
                                         [&commands, kind = *light] { CreateMenu::DrawLight(commands, kind); });
            continue;
        }
        shell.GetMenuBar().AddCommand(entry.menu, entry.id);
    }
}

} // namespace reality::editor
