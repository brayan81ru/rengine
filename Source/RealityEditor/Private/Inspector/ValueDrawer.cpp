#include "ValueDrawer.h"

#include "ValueField.h"

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Properties/PropertyReading.h>

namespace reality::editor
{

void ValueDrawer::Draw(const InspectorContext& context, const PropertyHandle& property,
                       const PropertyDescription& description, PropertyReading& reading)
{
    const editorui::EditResult result = ValueField::Draw(context, *description.m_type, *description.m_metadata,
                                                         reading.m_value.m_value, reading.m_mixedComponents);
    static_cast<void>(context.session.Apply(property, result, reading.m_value));
}

} // namespace reality::editor
