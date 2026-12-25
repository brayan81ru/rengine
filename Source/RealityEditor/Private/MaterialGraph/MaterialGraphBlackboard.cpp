#include <RealityEditor/MaterialGraph/MaterialGraphBlackboard.h>

#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/MaterialGraph/MaterialGraphDocument.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/Section.h>
#include <RealityEditorUI/Widgets/TextField.h>

#include <imgui.h>

#include <cstdio>
#include <string_view>
#include <variant>
#include <vector>

namespace reality::editor
{
namespace
{

using assetmeta::MaterialGraphEdits;
using assetmeta::MaterialGraphSource;

void AddParameter(MaterialGraphDocument& document, const char* name, core::MaterialParameterType type, bool isColor)
{
    static_cast<void>(document.Edit("Add Parameter", [name, type, isColor](MaterialGraphSource& source) {
        assetmeta::MaterialGraphParameter parameter;
        parameter.m_desc.m_name = MaterialGraphEdits::MakeUniqueName(source, name);
        parameter.m_desc.m_type = type;
        if (isColor)
        {
            parameter.m_desc.m_defaultValue = {1.0f, 1.0f, 1.0f, 1.0f};
            parameter.m_desc.m_metadata.emplace(std::string(core::PropertyMetadata::kColor), true);
        }
        source.m_parameters.push_back(std::move(parameter));
        return true;
    }));
}

const char* TypeName(core::MaterialParameterType type) noexcept
{
    switch (type)
    {
    case core::MaterialParameterType::Float: return "Float";
    case core::MaterialParameterType::Float2: return "Float2";
    case core::MaterialParameterType::Float3: return "Float3";
    case core::MaterialParameterType::Float4: return "Float4";
    }
    return "";
}

} // namespace

void MaterialGraphBlackboard::Draw(MaterialGraphDocument& document, const InspectorContext& context)
{
    std::string removed;
    std::string moved;
    std::size_t movedTo = 0;
    // One row of the list; what is open shows its name and its fields.
    const auto row = [&](const std::string& name, const char* kind, std::size_t index) {
        ImGui::PushID(name.c_str());
        char label[192];
        std::snprintf(label, sizeof(label), "%s  (%s)", name.c_str(), kind);
        const bool isOpen = m_open == name;
        if (ImGui::Selectable(label, isOpen))
        {
            m_open = isOpen ? std::string() : name;
        }
        if (ImGui::BeginDragDropSource())
        {
            ImGui::SetDragDropPayload(kPayload, name.c_str(), name.size() + 1);
            ImGui::Text("Add a node that reads %s", name.c_str());
            ImGui::EndDragDropSource();
        }
        // Dropped on another entry of its list, it takes its place.
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* const payload = ImGui::AcceptDragDropPayload(kPayload))
            {
                moved = static_cast<const char*>(payload->Data);
                movedTo = index;
            }
            ImGui::EndDragDropTarget();
        }
        if (m_open == name)
        {
            ImGui::Indent();
            if (m_renaming != name)
            {
                m_newName = name;
            }
            ImGui::SetNextItemWidth(-90.0f);
            const editorui::EditResult result = editorui::TextField("##Name", m_newName, "Name");
            if (result.started)
            {
                m_renaming = name;
            }
            ImGui::SameLine();
            if (editorui::Button("Remove"))
            {
                removed = name;
            }
            ImGui::BeginDisabled(index == 0);
            if (editorui::Button("Move Up"))
            {
                moved = name;
                movedTo = index - 1;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (editorui::Button("Move Down"))
            {
                moved = name;
                movedTo = index + 1;
            }
            if (m_renaming == name && (result.finished || result.cancelled))
            {
                const std::string wanted = m_newName;
                m_renaming.clear();
                if (result.finished && wanted != name
                    && document.Edit("Rename", [&name, &wanted](MaterialGraphSource& source) {
                           return MaterialGraphEdits::Rename(source, name, wanted);
                       }))
                {
                    m_open = wanted;
                }
            }
            for (PropertyAddress& address : document.GetProperties().GetFields(m_open))
            {
                PropertyTree::DrawProperty(
                    context, PropertyHandle(document.GetProperties(), {PropertyObject{}}, std::move(address)));
            }
            ImGui::Unindent();
        }
        ImGui::PopID();
    };

    if (editorui::SectionHeader("Parameters", editorui::Icon::Sliders))
    {
        if (editorui::Button("+ Float"))
        {
            AddParameter(document, "Value", core::MaterialParameterType::Float, false);
        }
        ImGui::SameLine();
        if (editorui::Button("+ Float2"))
        {
            AddParameter(document, "Vector", core::MaterialParameterType::Float2, false);
        }
        ImGui::SameLine();
        if (editorui::Button("+ Color"))
        {
            AddParameter(document, "Color", core::MaterialParameterType::Float4, true);
        }
        // Names only: an edit below changes the list.
        std::vector<std::pair<std::string, const char*>> names;
        for (const auto& parameter : document.GetSource().m_parameters)
        {
            names.emplace_back(parameter.m_desc.m_name, TypeName(parameter.m_desc.m_type));
        }
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            row(names[i].first, names[i].second, i);
        }
    }
    if (editorui::SectionHeader("Textures", editorui::Icon::Texture))
    {
        const auto addTexture = [&document](const char* name, core::MaterialTextureUsage usage) {
            static_cast<void>(document.Edit("Add Texture", [name, usage](MaterialGraphSource& source) {
                assetmeta::MaterialGraphTexture texture;
                texture.m_source.m_name = MaterialGraphEdits::MakeUniqueName(source, name);
                texture.m_usage = usage;
                source.m_textures.push_back(std::move(texture));
                return true;
            }));
        };
        if (editorui::Button("+ Color##Texture"))
        {
            addTexture("Texture", core::MaterialTextureUsage::Color);
        }
        ImGui::SameLine();
        if (editorui::Button("+ Normal##Texture"))
        {
            addTexture("Normal", core::MaterialTextureUsage::Normal);
        }
        ImGui::SameLine();
        if (editorui::Button("+ Data##Texture"))
        {
            addTexture("Data", core::MaterialTextureUsage::Data);
        }
        std::vector<std::pair<std::string, const char*>> names;
        for (const auto& texture : document.GetSource().m_textures)
        {
            names.emplace_back(texture.m_source.m_name,
                               texture.m_usage == core::MaterialTextureUsage::Normal     ? "Normal"
                               : texture.m_usage == core::MaterialTextureUsage::Data     ? "Data"
                                                                                         : "Color");
        }
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            row(names[i].first, names[i].second, i);
        }
    }
    if (!moved.empty())
    {
        static_cast<void>(document.Edit("Reorder", [&moved, movedTo](MaterialGraphSource& source) {
            return MaterialGraphEdits::Move(source, moved, movedTo);
        }));
    }
    if (!removed.empty())
    {
        static_cast<void>(document.Edit("Remove " + removed, [&removed](MaterialGraphSource& source) {
            return MaterialGraphEdits::Remove(source, removed);
        }));
        m_open.clear();
    }
}

} // namespace reality::editor
