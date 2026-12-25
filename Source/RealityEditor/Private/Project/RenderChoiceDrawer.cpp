#include "RenderChoiceDrawer.h"

#include "RenderSettingLookup.h"

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Project/RenderSetting.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <imgui.h>

#include <cstdint>
#include <string>

namespace reality::editor
{

void RenderChoiceDrawer::Draw(const InspectorContext& context, const PropertyHandle& property,
                              const PropertyDescription& description, PropertyReading& reading)
{
    const RenderSetting* const setting = RenderSettingLookup::Find(description.m_name);
    std::int32_t* const value = reading.m_value.Get<std::int32_t>();
    if (setting == nullptr || value == nullptr)
    {
        return;
    }
    const std::string current = RenderSettingLookup::FormatChoice(*setting, *value);
    if (!ImGui::BeginCombo("##Value", current.c_str()))
    {
        return;
    }
    for (const RenderChoice& choice : setting->m_choices)
    {
        if (ImGui::Selectable(choice.m_name, choice.m_value == *value) && choice.m_value != *value)
        {
            *value = choice.m_value;
            static_cast<void>(
                context.session.SetOnce(property, reading.m_value, "Edit " + std::string(setting->m_label)));
        }
    }
    ImGui::EndCombo();
}

} // namespace reality::editor
