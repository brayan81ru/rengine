#include <RealityEditor/Inspector/MeshComponentInspector.h>

#include "../Scene/MeshMaterials.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/EngineContent.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>

#include <imgui.h>

#include <cstdio>
#include <string>
#include <vector>

namespace reality::editor
{
namespace
{

struct Slot
{
    core::AssetId shown{}; // What is drawn.
    bool isOwn = false;    // From the component, not from the mesh.
};

Slot ReadSlot(const PropertyHandle& materials, PropertyObject object, const engine::RenderMeshInfo& info,
              std::size_t slot)
{
    const PropertyValue value = materials.GetSource().Read(object, materials.GetAddress());
    const auto* const own = value.Get<std::vector<core::AssetId>>();
    if (own != nullptr && slot < own->size() && (*own)[slot].m_value != 0)
    {
        return {(*own)[slot], true};
    }
    return {info.materials[slot].m_value != 0 ? info.materials[slot] : core::EngineContent::kDefaultMaterial, false};
}

void DrawSlot(const InspectorContext& context, const PropertyHandle& materials, const engine::RenderMeshInfo& info,
              std::size_t slot)
{
    char fallback[24];
    std::snprintf(fallback, sizeof(fallback), "Slot %zu", slot);
    const std::string name =
        slot < info.slotNames.size() && !info.slotNames[slot].empty() ? info.slotNames[slot] : std::string(fallback);
    if (!editorui::MatchesSearch(name, context.filter) && !PropertyTree::Matches(materials, context.filter))
    {
        return;
    }
    const std::span<const PropertyObject> objects = materials.GetObjects();
    const Slot first = ReadSlot(materials, objects.front(), info, slot);
    bool isMixed = false;
    bool isOwn = false;
    for (const PropertyObject object : objects)
    {
        const Slot next = ReadSlot(materials, object, info, slot);
        isMixed = isMixed || next.shown != first.shown;
        isOwn = isOwn || next.isOwn;
    }

    char tooltip[64];
    std::snprintf(tooltip, sizeof(tooltip), "Material of the slot %zu of the mesh.", slot);
    ImGui::PushID(static_cast<int>(slot));
    editorui::PropertyRow row({.label = name.c_str(),
                               .tooltip = tooltip,
                               .isModified = isOwn,
                               .isEnabled = !materials.IsReadOnly()});
    core::AssetId material = first.shown;
    editorui::EditResult result;
    if (context.assets != nullptr)
    {
        result = context.assets->Draw(material, core::AssetType::Material, isMixed, true, !isOwn);
    }
    else
    {
        editorui::MutedText("No catalog of assets");
    }
    const bool isReset = row.End();
    if (result.changed || isReset)
    {
        context.session.Finish();
        MeshMaterials::Write(context.session, materials, static_cast<std::uint32_t>(slot),
                             isReset ? core::AssetId{} : material);
    }
    ImGui::PopID();
}

void DrawMaterials(const InspectorContext& context, const PropertyHandle& component)
{
    const PropertyReading mesh = component.GetChild("Mesh").Read();
    const core::AssetId* const id = mesh.m_value.Get<core::AssetId>();
    if (mesh.IsMixed())
    {
        editorui::MutedText("The selected entities have different meshes: no materials to show.");
        return;
    }
    if (id == nullptr || id->m_value == 0 || context.scene == nullptr)
    {
        return;
    }
    const engine::RenderMeshInfo* const info = context.scene->FindMesh(*id);
    if (info == nullptr)
    {
        editorui::MutedText("Loading the slots of the mesh...");
        return;
    }
    const PropertyHandle materials = component.GetChild("Materials");
    for (std::size_t slot = 0; slot < info->materials.size(); ++slot)
    {
        DrawSlot(context, materials, *info, slot);
    }
}

} // namespace

void MeshComponentInspector::Draw(const InspectorContext& context, const PropertyHandle& component)
{
    const PropertyDescription description = component.Describe();
    if (!description)
    {
        return;
    }
    for (const core::PropertyInfo& info : description.m_type->m_properties)
    {
        if (info.m_isDeprecated)
        {
            continue;
        }
        if (info.m_name == "Materials")
        {
            DrawMaterials(context, component);
        }
        else
        {
            PropertyTree::DrawProperty(context, component.GetChild(info.m_name));
        }
    }
}

} // namespace reality::editor
