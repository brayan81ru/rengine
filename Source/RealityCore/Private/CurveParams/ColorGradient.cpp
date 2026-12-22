#include <RealityCore/CurveParams/ColorGradient.h>

#include <RealityCore/Reflection/TypeBuilder.h>

#include <algorithm>

namespace reality::core
{

glm::vec4 ColorGradient::Evaluate(float time) const noexcept
{
    const glm::vec3 color = m_color.GetKeys().empty() ? glm::vec3(1.0f) : m_color.Evaluate(time);
    const float opacity = m_opacity.GetKeys().empty() ? 1.0f : m_opacity.Evaluate(time);
    return glm::vec4(glm::max(color, glm::vec3(0.0f)), std::clamp(opacity, 0.0f, 1.0f));
}

float ColorGradient::GetStartTime() const noexcept
{
    if (m_color.GetKeys().empty())
    {
        return m_opacity.GetStartTime();
    }
    if (m_opacity.GetKeys().empty())
    {
        return m_color.GetStartTime();
    }
    return std::min(m_color.GetStartTime(), m_opacity.GetStartTime());
}

float ColorGradient::GetEndTime() const noexcept
{
    if (m_color.GetKeys().empty())
    {
        return m_opacity.GetEndTime();
    }
    if (m_opacity.GetKeys().empty())
    {
        return m_color.GetEndTime();
    }
    return std::max(m_color.GetEndTime(), m_opacity.GetEndTime());
}

bool ColorGradient::IsValid() const noexcept
{
    return m_color.IsValid() && m_opacity.IsValid();
}

void ColorGradient::RegisterType(TypeRegistry& registry)
{
    TypeBuilder<ColorGradient>(registry, "ColorGradient")
        .Property<&ColorGradient::m_color>("Color")
        .Property<&ColorGradient::m_opacity>("Opacity");
}

} // namespace reality::core
