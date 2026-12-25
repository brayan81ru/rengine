#pragma once

#include <RealityEditor/Inspector/IPropertyDrawer.h>

#include <string_view>

namespace reality::editor
{

// A combo with the RenderSetting::m_choices of an integer CVar, for the properties of ProjectPropertySource that have kKey.
// A value that is not one of them is shown as a number and stays until another one is chosen.
class RenderChoiceDrawer final : public IPropertyDrawer
{
public:
    static constexpr std::string_view kKey = "RenderChoices";

    void Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription& description,
              PropertyReading& reading) override;
};

} // namespace reality::editor
