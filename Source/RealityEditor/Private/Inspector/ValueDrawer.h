#pragma once

#include <RealityEditor/Inspector/IPropertyDrawer.h>

namespace reality::editor
{

// The drawer of a single value that ValueField knows: color, layer mask, long text, asset, tag and reference.
class ValueDrawer final : public IPropertyDrawer
{
public:
    void Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription& description,
              PropertyReading& reading) override;
};

} // namespace reality::editor
