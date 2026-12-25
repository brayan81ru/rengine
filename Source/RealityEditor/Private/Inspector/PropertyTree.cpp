#include <RealityEditor/Inspector/PropertyTree.h>

#include "../Properties/PropertyValues.h"
#include "MetadataReader.h"
#include "ValueField.h"

#include <RealityCore/Reflection/PropertyCondition.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/PropertyOverrideCommand.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Inspector/IPropertyDrawer.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Properties/IPropertyOverrides.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/CheckboxField.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reality::editor
{
namespace
{

using core::PropertyMetadata;

int s_depth = 0; // Of the branches that are open. Game Thread.

std::string LabelOf(const PropertyDescription& description)
{
    const char* const name = MetadataReader::GetText(*description.m_metadata, PropertyMetadata::kDisplayName);
    return name != nullptr ? std::string(name) : std::string(description.m_name);
}

bool IsBranch(const core::TypeInfo& type) noexcept
{
    return type.m_kind == core::TypeKind::Struct && !ValueField::IsLeafStruct(type);
}

// The condition of the key, evaluated on the struct that has the property, of the first object.
bool Passes(const PropertyHandle& property, const PropertyDescription& description, std::string_view key)
{
    const char* const condition = MetadataReader::GetText(*description.m_metadata, key);
    if (condition == nullptr)
    {
        return true;
    }
    PropertyAddress address = property.GetAddress();
    const std::size_t dot = address.m_path.rfind('.');
    address.m_path.resize(dot == std::string::npos ? 0 : dot);
    const PropertyValue parent = property.GetSource().Read(property.GetObjects().front(), address);
    return !parent || core::PropertyCondition::Evaluate(*parent.m_type, parent.m_value, condition);
}

void Reset(const InspectorContext& context, const PropertyHandle& property, const std::string& label)
{
    const PropertyValue standard = property.GetSource().ReadDefault(property.GetAddress());
    if (standard)
    {
        static_cast<void>(context.session.SetOnce(property, standard, "Reset " + label));
    }
}

// The check box of a value that may be inherited: in every object or in none.
void DrawOverride(const InspectorContext& context, const PropertyHandle& property, const std::string& label)
{
    const std::vector<PropertyObject> objects(property.GetObjects().begin(), property.GetObjects().end());
    const auto count = static_cast<std::size_t>(std::ranges::count_if(objects, [&](PropertyObject object) {
        return context.overrides->IsOverridden(object, property.GetAddress());
    }));
    bool isOverridden = count == objects.size();
    const bool isMixed = count != 0 && !isOverridden;
    const editorui::EditResult result = editorui::CheckboxField("##Override", isOverridden, isMixed);
    ImGui::SetItemTooltip("Override this value in this layer");
    if (result.changed)
    {
        context.session.Finish();
        context.session.GetHistory().Push(
            (isOverridden ? "Override " : "Inherit ") + label,
            std::make_unique<PropertyOverrideCommand>(property.GetSource(), *context.overrides, property.GetAddress(),
                                                      objects, isOverridden));
    }
}

// Under the field: where the value comes from, and what limits it.
void DrawOrigin(const InspectorContext& context, const PropertyHandle& property)
{
    std::string origin;
    std::string limit;
    bool isFirst = true;
    for (const PropertyObject object : property.GetObjects())
    {
        std::string next = context.overrides->GetOrigin(object, property.GetAddress());
        if (isFirst)
        {
            origin = std::move(next);
            isFirst = false;
        }
        else if (next != origin)
        {
            origin = "Different sources";
        }
        if (limit.empty())
        {
            limit = context.overrides->GetLimit(object, property.GetAddress());
        }
    }
    const editorui::FontScope font(editorui::FontRole::Small);
    if (!limit.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, editorui::EditorTheme::Get().GetPalette().warning);
        ImGui::TextWrapped("%s", limit.c_str());
        ImGui::PopStyleColor();
    }
    else if (!origin.empty())
    {
        editorui::MutedText(origin.c_str());
    }
}

// The elements are written through the whole array.
void DrawElements(const InspectorContext& context, const PropertyHandle& property,
                  const PropertyDescription& description, PropertyReading& reading)
{
    const core::TypeInfo& type = *description.m_type;
    const core::TypeInfo& element = *type.m_elementType;
    void* const array = reading.m_value.m_value;
    const std::size_t size = type.m_array.m_getSize(array);
    // Of the property, such as AssetType.
    const core::Metadata& metadata = *description.m_metadata;

    for (std::size_t i = 0; i < size; ++i)
    {
        ImGui::PushID(static_cast<int>(i));
        char label[32];
        std::snprintf(label, sizeof(label), "[%zu]", i);
        editorui::PropertyRow row({.label = label, .depth = s_depth + 1});
        const float button = ImGui::GetFrameHeight();
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        ImGui::PushItemWidth(std::max(ImGui::CalcItemWidth() - (button + spacing) * 3.0f, 1.0f));
        editorui::EditResult result;
        if (IsBranch(element))
        {
            editorui::MutedText(element.m_name.c_str());
        }
        else
        {
            result = ValueField::Draw(context, element, metadata, type.m_array.m_getElement(array, i), 0);
        }
        ImGui::PopItemWidth();
        static_cast<void>(context.session.Apply(property, result, reading.m_value));

        std::size_t other = i;
        ImGui::SameLine();
        if (editorui::IconButton("##Up", editorui::Icon::ArrowLeft, "Move up") && i > 0)
        {
            other = i - 1;
        }
        ImGui::SameLine();
        if (editorui::IconButton("##Down", editorui::Icon::ChevronDown, "Move down") && i + 1 < size)
        {
            other = i + 1;
        }
        ImGui::SameLine();
        const bool isRemoved = editorui::IconButton("##Remove", editorui::Icon::Trash, "Remove element");
        row.End();
        ImGui::PopID();
        if (other == i && !isRemoved)
        {
            continue;
        }
        // The new order, taken from another copy of the array: the elements may be of any type.
        const PropertyValue source = property.GetSource().Read(property.GetObjects().front(), property.GetAddress());
        if (!source)
        {
            return;
        }
        const auto copy = [&](std::size_t from, std::size_t to) {
            static_cast<void>(PropertyValues::Copy(property.GetSource().GetTypes(), element,
                                                   type.m_array.m_getElement(source.m_value, from),
                                                   type.m_array.m_getElement(array, to)));
        };
        if (isRemoved)
        {
            for (std::size_t j = i; j + 1 < size; ++j)
            {
                copy(j + 1, j);
            }
            type.m_array.m_resize(array, size - 1);
        }
        else
        {
            copy(i, other);
            copy(other, i);
        }
        static_cast<void>(context.session.SetOnce(property, reading.m_value, "Edit " + LabelOf(description)));
        return;
    }
}

int DrawArray(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription& description,
              PropertyReading& reading)
{
    const std::string label = LabelOf(description);
    const bool isEnabled = !property.IsReadOnly();
    editorui::PropertyRow row({.label = label.c_str(),
                               .tooltip = MetadataReader::GetText(*description.m_metadata, PropertyMetadata::kTooltip),
                               .depth = s_depth,
                               .isModified = property.IsModified(),
                               .isEnabled = isEnabled});
    const core::TypeInfo& type = *description.m_type;
    bool isOpen = false;
    bool isAdded = false;
    if (reading.IsMixed())
    {
        editorui::MutedText("Different in the selection");
    }
    else
    {
        char text[48];
        std::snprintf(text, sizeof(text), "%zu elements###Elements", type.m_array.m_getSize(reading.m_value.m_value));
        isOpen = ImGui::TreeNodeEx(text, ImGuiTreeNodeFlags_NoTreePushOnOpen);
        ImGui::SameLine();
        isAdded = editorui::IconButton("##Add", editorui::Icon::Plus, "Add element");
    }
    if (row.End())
    {
        Reset(context, property, label);
    }
    else if (isAdded)
    {
        type.m_array.m_resize(reading.m_value.m_value, type.m_array.m_getSize(reading.m_value.m_value) + 1);
        static_cast<void>(context.session.SetOnce(property, reading.m_value, "Edit " + label));
    }
    else if (isOpen)
    {
        DrawElements(context, property, description, reading);
    }
    return 1;
}

} // namespace

int PropertyTree::Draw(const InspectorContext& context, const PropertyHandle& property)
{
    const PropertyDescription description = property.Describe();
    if (!description || description.m_type->m_kind != core::TypeKind::Struct)
    {
        return 0;
    }
    std::vector<const core::PropertyInfo*> properties;
    for (const core::PropertyInfo& info : description.m_type->m_properties)
    {
        if (!info.m_isDeprecated)
        {
            properties.push_back(&info);
        }
    }
    std::ranges::stable_sort(properties, {}, [](const core::PropertyInfo* info) {
        return MetadataReader::GetNumber(info->m_metadata, PropertyMetadata::kOrder, 0.0);
    });
    int rows = 0;
    for (const core::PropertyInfo* const info : properties)
    {
        rows += DrawProperty(context, property.GetChild(info->m_name));
    }
    return rows;
}

int PropertyTree::DrawProperty(const InspectorContext& context, const PropertyHandle& property)
{
    const PropertyDescription description = property.Describe();
    if (!description || MetadataReader::GetFlag(*description.m_metadata, PropertyMetadata::kHidden)
        || !Matches(property, context.filter) || !Passes(property, description, PropertyMetadata::kVisibleIf))
    {
        return 0;
    }
    PropertyReading reading = property.Read();
    if (!reading.m_value)
    {
        return 0;
    }
    const std::string label = LabelOf(description);
    const char* const tooltip = MetadataReader::GetText(*description.m_metadata, PropertyMetadata::kTooltip);
    IPropertyDrawer* const drawer = context.registry.FindDrawer(description);
    const core::TypeInfo& type = *description.m_type;

    ImGui::PushID(description.m_name.data(), description.m_name.data() + description.m_name.size());
    int rows = 1;
    if (drawer == nullptr && IsBranch(type))
    {
        const std::string name = label + "###Branch";
        ImGui::Indent(static_cast<float>(s_depth) * ImGui::GetStyle().IndentSpacing);
        const bool isOpen =
            ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_NoTreePushOnOpen);
        ImGui::Unindent(static_cast<float>(s_depth) * ImGui::GetStyle().IndentSpacing);
        if (isOpen)
        {
            ++s_depth;
            // What matches by its own name shows all of it.
            InspectorContext inside = context;
            if (editorui::MatchesSearch(label, context.filter))
            {
                inside.filter = {};
            }
            rows += Draw(inside, property);
            --s_depth;
        }
    }
    else if (drawer == nullptr && type.m_kind == core::TypeKind::Array)
    {
        rows = DrawArray(context, property, description, reading);
    }
    else
    {
        const bool isEnabled = !property.IsReadOnly() && Passes(property, description, PropertyMetadata::kEnabledIf);
        const bool canOverride = context.overrides != nullptr
            && context.overrides->CanOverride(property.GetObjects().front(), property.GetAddress());
        // The check box stays enabled when the field is not.
        editorui::PropertyRow row({.label = label.c_str(),
                                   .tooltip = tooltip,
                                   .depth = s_depth,
                                   .isModified = property.IsModified() && (isEnabled || !canOverride),
                                   .isEnabled = isEnabled || canOverride});
        if (canOverride)
        {
            DrawOverride(context, property, label);
            ImGui::SameLine();
            ImGui::PushItemWidth(
                std::max(ImGui::CalcItemWidth() - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x, 1.0f));
            ImGui::BeginDisabled(!isEnabled);
        }
        if (drawer != nullptr)
        {
            drawer->Draw(context, property, description, reading);
        }
        else
        {
            const editorui::EditResult result = ValueField::Draw(
                context, type, *description.m_metadata, reading.m_value.m_value, reading.m_mixedComponents);
            static_cast<void>(context.session.Apply(property, result, reading.m_value));
        }
        if (canOverride)
        {
            ImGui::EndDisabled();
            ImGui::PopItemWidth();
            DrawOrigin(context, property);
        }
        if (row.End())
        {
            Reset(context, property, label);
        }
    }
    ImGui::PopID();
    return rows;
}

bool PropertyTree::Matches(const PropertyHandle& property, std::string_view filter)
{
    if (filter.empty())
    {
        return true;
    }
    const PropertyDescription description = property.Describe();
    if (!description)
    {
        return false;
    }
    if (editorui::MatchesSearch(LabelOf(description), filter)
        || editorui::MatchesSearch(description.m_name, filter))
    {
        return true;
    }
    return IsBranch(*description.m_type)
        && std::ranges::any_of(description.m_type->m_properties, [&property, filter](const core::PropertyInfo& info) {
               return !info.m_isDeprecated && Matches(property.GetChild(info.m_name), filter);
           });
}

} // namespace reality::editor
