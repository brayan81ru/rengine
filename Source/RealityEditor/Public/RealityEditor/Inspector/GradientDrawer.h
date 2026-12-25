#pragma once

#include <RealityEditor/Inspector/IPropertyDrawer.h>

namespace reality::editor
{

// The core::ColorGradient properties: a bar in the row that opens editorui::GradientField.
class GradientDrawer final : public IPropertyDrawer
{
public:
    void Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription& description,
              PropertyReading& reading) override;
};

} // namespace reality::editor
