#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Inspector/IPropertyDrawer.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <optional>
#include <vector>

namespace reality::editor
{

// A "DQuat" as three angles in degrees, see EulerAngles. Editing X of several objects leaves their Y and their Z alone, so
// it writes to each one its own rotation.
//
// It remembers the angles of the last property that was edited, of each object, while they represent its rotation.
class RotationDrawer final : public IPropertyDrawer
{
public:
    void Draw(const InspectorContext& context, const PropertyHandle& property, const PropertyDescription& description,
              PropertyReading& reading) override;

private:
    std::optional<PropertyHandle> m_property;
    std::vector<glm::dvec3> m_angles; // One for each object.
};

} // namespace reality::editor
