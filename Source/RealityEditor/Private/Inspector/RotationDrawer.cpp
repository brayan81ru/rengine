#include <RealityEditor/Inspector/RotationDrawer.h>

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Properties/EulerAngles.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyReading.h>
#include <RealityEditorUI/Widgets/VectorField.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <span>

namespace reality::editor
{
namespace
{

constexpr double kSameAngle = 1e-6; // Degrees.
constexpr double kStep = 0.5; // Degrees for each pixel of a drag.

} // namespace

void RotationDrawer::Draw(const InspectorContext& context, const PropertyHandle& property,
                          const PropertyDescription&, PropertyReading& reading)
{
    const std::span<const PropertyObject> objects = property.GetObjects();
    const bool isSame = m_property && *m_property == property && m_angles.size() == objects.size();
    if (!isSame)
    {
        m_property = property;
        m_angles.assign(objects.size(), glm::dvec3(0.0));
    }
    std::uint8_t mixed = 0;
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        const PropertyValue value = property.GetSource().Read(objects[i], property.GetAddress());
        const glm::dquat* const rotation = value.Get<glm::dquat>();
        if (rotation == nullptr)
        {
            return;
        }
        if (!isSame || !EulerAngles::Represents(m_angles[i], *rotation))
        {
            m_angles[i] = EulerAngles::FromRotation(*rotation);
        }
        for (glm::length_t c = 0; c < 3; ++c)
        {
            if (std::abs(m_angles[i][c] - m_angles[0][c]) > kSameAngle)
            {
                mixed = static_cast<std::uint8_t>(mixed | (1u << c));
            }
        }
    }

    glm::dvec3 edited = m_angles[0];
    editorui::NumericFieldDesc<double> desc;
    desc.step = static_cast<float>(kStep);
    const editorui::EditResult result = editorui::VectorField("##Value", edited, desc, mixed);

    PropertyEditSession& session = context.session;
    glm::dquat* const target = reading.m_value.Get<glm::dquat>();
    // Each object gets its own rotation: the axes that did not change are its own.
    const auto write = [&] {
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            for (glm::length_t c = 0; c < 3; ++c)
            {
                if ((result.changedComponents & (1u << c)) != 0)
                {
                    m_angles[i][c] = edited[c];
                }
            }
            *target = EulerAngles::ToRotation(m_angles[i]);
            static_cast<void>(session.Set(objects[i], reading.m_value));
        }
    };
    const auto close = [&] {
        if (result.cancelled)
        {
            session.Cancel();
        }
        else if (result.finished)
        {
            session.Finish();
        }
    };
    const bool wasOpen = session.IsEditing(property);
    if (wasOpen)
    {
        session.KeepAlive();
        if (result.changed)
        {
            write();
        }
        close();
    }
    if (result.started)
    {
        session.Begin(property);
        if (!wasOpen)
        {
            if (result.changed)
            {
                write();
            }
            close();
        }
    }
}

} // namespace reality::editor
