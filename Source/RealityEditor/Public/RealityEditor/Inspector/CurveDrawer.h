#pragma once

#include <RealityEditor/Inspector/IPropertyDrawer.h>

namespace reality::editor
{

// The core::ParameterCurve properties, of the four types: a small plot in the row that opens editorui::CurveField.
class CurveDrawer final : public IPropertyDrawer
{
public:
    void Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription& description,
              PropertyReading& reading) override;
};

} // namespace reality::editor
