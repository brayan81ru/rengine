#include <RealityEditor/Application/CreateMenu.h>
#include <RealityEditor/Scene/LightPresetItem.h>
#include <RealityEditor/Application/SceneEditCommands.h>

#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Scene/EntityTemplates.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/SceneBounds.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace reality::editor
{
namespace
{

// The panel of HierarchyPanel.
constexpr const char* kExplorerPanel = "scene.explorer";

std::vector<engine::SceneEntityId> Selected(const SceneEditState& state)
{
    const auto entities = state.GetSelection().GetEntities();
    return {entities.begin(), entities.end()};
}

// A shortcut that only acts in the hierarchy and in the viewport.
void AddLocal(editorui::CommandRegistry& commands, editorui::CommandDesc command)
{
    editorui::CommandDesc viewport = command;
    viewport.id += ".viewport";
    viewport.panel = EditorShell::kViewportPanel;
    command.panel = kExplorerPanel;
    commands.Add(std::move(command));
    commands.Add(std::move(viewport));
}

} // namespace

void SceneEditCommands::Add(editorui::CommandRegistry& commands, SceneEditState& state, EditorCamera& camera,
                            editorui::DialogManager& dialogs, editorui::ToastManager& toasts)
{
    using editorui::Icon;
    const auto hasSelection = [&state] { return !state.GetSelection().IsEmpty(); };

    commands.Add({.id = "edit.undo",
                  .label = "Undo",
                  .icon = Icon::Reset,
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_Z,
                  .isRepeated = true,
                  .execute = [&state] { state.Undo(); },
                  .isEnabled = [&state] { return state.GetHistory().CanUndo() || state.GetSession().IsEditing(); }});
    commands.Add({.id = "edit.redo",
                  .label = "Redo",
                  .icon = Icon::Refresh,
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_Y,
                  .isRepeated = true,
                  .execute = [&state] { state.Redo(); },
                  .isEnabled = [&state] { return state.GetHistory().CanRedo(); }});
    commands.Add({.id = "edit.rename",
                  .label = "Rename Entity",
                  .shortcut = ImGuiKey_F2,
                  .execute =
                      [&state, &dialogs, &toasts] {
                          const engine::SceneContext context = state.GetScene().GetContext();
                          const engine::SceneEntityId active = state.GetSelection().GetActive();
                          const engine::Entity entity = context.ids.Find(active);
                          if (entity == engine::kNullEntity)
                          {
                              return;
                          }
                          const std::string name = EntityAppearance::GetName(context.world, entity);
                          std::string label = "New name for '" + name + "'";
                          if (state.GetSelection().GetCount() > 1)
                          {
                              label += " (only this one of " + std::to_string(state.GetSelection().GetCount())
                                  + " selected)";
                          }
                          dialogs.ShowPrompt(
                              {.title = "Rename Entity", .label = label, .value = name, .confirmLabel = "Rename"},
                              [&state, &toasts, active, name](const std::string& value) {
                                  if (SceneOperations(state).Rename(active, value))
                                  {
                                      toasts.Show(editorui::MessageSeverity::Success, "Entity renamed",
                                                  name + " -> " + value);
                                  }
                              });
                      },
                  .isEnabled = hasSelection});
    commands.Add({.id = "edit.duplicate",
                  .label = "Duplicate Entities",
                  .icon = Icon::Duplicate,
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_D,
                  .execute = [&state] { SceneOperations(state).Duplicate(Selected(state)); },
                  .isEnabled = hasSelection});
    AddLocal(commands,
             {.id = "edit.delete",
              .label = "Delete Entities",
              .icon = Icon::Trash,
              .shortcut = ImGuiKey_Delete,
              .execute =
                  [&state, &dialogs, &toasts] {
                      std::vector<engine::SceneEntityId> entities = Selected(state);
                      const std::string message = "Delete " + std::to_string(entities.size())
                          + (entities.size() == 1 ? " entity" : " entities") + " and their children?";
                      dialogs.ShowConfirm({.title = "Delete Entities",
                                           .message = message,
                                           .confirmLabel = "Delete",
                                           .isDestructive = true},
                                          [&state, &toasts, entities = std::move(entities)] {
                                              if (SceneOperations(state).Delete(entities))
                                              {
                                                  toasts.Show(editorui::MessageSeverity::Info, "Entities deleted",
                                                              "Undo with Ctrl+Z");
                                              }
                                          });
                  },
              .isEnabled = hasSelection});
    commands.Add({.id = "edit.selectAll",
                  .label = "Select All",
                  .shortcut = ImGuiMod_Ctrl | ImGuiKey_A,
                  .execute = [&state] {
                      const engine::SceneContext context = state.GetScene().GetContext();
                      std::vector<engine::SceneEntityId> ids;
                      for (const engine::Entity entity : context.world.GetRegistry().view<engine::Entity>())
                      {
                          ids.push_back(context.ids.GetOrCreate(entity));
                      }
                      state.GetSelection().Set(ids);
                  }});
    AddLocal(commands, {.id = "edit.deselect",
                        .label = "Deselect",
                        .shortcut = ImGuiKey_Escape,
                        .execute = [&state] { state.GetSelection().Clear(); },
                        .isEnabled = hasSelection});
    AddLocal(commands, {.id = "view.focus",
                        .label = "Focus Selection",
                        .icon = Icon::Focus,
                        .shortcut = ImGuiKey_F,
                        .execute =
                            [&state, &camera] {
                                SceneBounds::Focus(state.GetScene(), state.GetSelection().GetEntities(), camera);
                            },
                        .isEnabled = hasSelection});
    for (int i = 0; i < static_cast<int>(EntityTemplate::Count); ++i)
    {
        const auto kind = static_cast<EntityTemplate>(i);
        commands.Add({.id = EntityTemplates::GetCommand(kind),
                      .label = EntityTemplates::GetName(kind),
                      .execute = [&state, kind] { SceneOperations(state).Create(kind); }});
    }
    for (const EntityTemplate kind :
         {EntityTemplate::DirectionalLight, EntityTemplate::PointLight, EntityTemplate::SpotLight})
    {
        const std::span<const LightPresetItem> presets = CreateMenu::GetPresets(kind);
        for (std::size_t i = 0; i < presets.size(); ++i)
        {
            commands.Add({.id = CreateMenu::GetCommand(kind, i),
                          .label = presets[i].m_name,
                          .execute = [&state, &item = presets[i]] { SceneOperations(state).CreateLight(item); }});
        }
    }
}

} // namespace reality::editor
