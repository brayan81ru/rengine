#include <RealityEditor/Inspector/LightInspector.h>

#include "MetadataReader.h"

#include <RealityCore/Math/ColorTemperature.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Scene/LightPresetList.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>

#include <imgui.h>

#include <algorithm>
#include <string>
#include <vector>

namespace reality::editor
{
namespace
{

template <class Component>
bool ApplyTo(const LightPresetItem& item, const PropertyValue& value)
{
    Component* const light = value.Get<Component>();
    if (light != nullptr)
    {
        LightPresetList::Apply(item, *light);
    }
    return light != nullptr;
}

// Each light keeps what belongs to the scene, so each one has its own value. One step of undo.
void ApplyPreset(const InspectorContext& context, const PropertyHandle& component, const LightPresetItem& item)
{
    context.session.Finish();
    context.session.Begin(component, std::string("Apply ") + item.m_name);
    for (const PropertyObject object : component.GetObjects())
    {
        const PropertyValue value = component.GetSource().Read(object, component.GetAddress());
        if (ApplyTo<engine::PointLightComponent>(item, value) || ApplyTo<engine::SpotLightComponent>(item, value)
            || ApplyTo<engine::DirectionalLightComponent>(item, value))
        {
            static_cast<void>(context.session.Set(object, value));
        }
    }
    context.session.Finish();
}

void DrawPresets(const InspectorContext& context, const PropertyHandle& component,
                 std::span<const LightPresetItem> presets)
{
    editorui::PropertyRow row({.label = "Preset",
                               .tooltip = "The values of a real lamp: color, intensity, range and size.",
                               .isEnabled = !component.IsReadOnly()});
    ImGui::SetNextItemWidth(ImGui::CalcItemWidth());
    if (ImGui::BeginCombo("##Value", "Choose..."))
    {
        for (const LightPresetItem& item : presets)
        {
            if (ImGui::Selectable(item.m_name))
            {
                ApplyPreset(context, component, item);
            }
        }
        ImGui::EndCombo();
    }
}

// Not stored: it writes the color and is estimated from it.
void DrawTemperature(const InspectorContext& context, const PropertyHandle& color)
{
    PropertyReading reading = color.Read();
    glm::vec3* const linear = reading.m_value.Get<glm::vec3>();
    if (linear == nullptr)
    {
        return;
    }
    const std::optional<float> estimated = core::ColorTemperature::EstimateKelvin(*linear);
    float kelvin = estimated.value_or(6500.0f);
    editorui::PropertyRow row({.label = "Temperature",
                               .tooltip = "Color temperature of a lamp. It sets the color.",
                               .isEnabled = !color.IsReadOnly()});
    const editorui::EditResult result = editorui::NumericField<float>(
        "##Value", kelvin,
        {.minimum = core::ColorTemperature::kMinKelvin,
         .maximum = core::ColorTemperature::kMaxKelvin,
         .softMinimum = core::ColorTemperature::kMinKelvin,
         .softMaximum = core::ColorTemperature::kMaxKelvin,
         .step = 10.0f,
         .format = "%.0f",
         .unit = "K"},
        reading.IsMixed() || !estimated);
    if (result.changed)
    {
        *linear = core::ColorTemperature::ToLinearSrgb(kelvin);
    }
    editorui::EditResult whole = result;
    whole.changedComponents = result.changed ? 0xFF : 0; // The number is one, the color three.
    static_cast<void>(context.session.Apply(color, whole, reading.m_value));
}

} // namespace

void LightInspector::Draw(const InspectorContext& context, const PropertyHandle& component)
{
    const PropertyDescription description = component.Describe();
    if (!description)
    {
        return;
    }
    if (editorui::MatchesSearch("Preset", context.filter))
    {
        DrawPresets(context, component, m_presets);
    }
    // In the order of PropertyTree::Draw, with the temperature after the color.
    std::vector<const core::PropertyInfo*> properties;
    for (const core::PropertyInfo& info : description.m_type->m_properties)
    {
        if (!info.m_isDeprecated)
        {
            properties.push_back(&info);
        }
    }
    std::ranges::stable_sort(properties, {}, [](const core::PropertyInfo* info) {
        return MetadataReader::GetNumber(info->m_metadata, core::PropertyMetadata::kOrder, 0.0);
    });
    for (const core::PropertyInfo* const info : properties)
    {
        const PropertyHandle property = component.GetChild(info->m_name);
        PropertyTree::DrawProperty(context, property);
        if (info->m_name == "Color"
            && (editorui::MatchesSearch("Temperature", context.filter)
                || PropertyTree::Matches(property, context.filter)))
        {
            DrawTemperature(context, property);
        }
    }
}

} // namespace reality::editor
