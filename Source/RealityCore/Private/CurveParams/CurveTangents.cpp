#include <RealityCore/CurveParams/CurveTangents.h>

#include <cmath>
#include <cstddef>
#include <type_traits>

namespace reality::core
{
namespace
{

template <CurveParamValue T>
constexpr glm::length_t ComponentCount() noexcept
{
    if constexpr (std::is_same_v<T, float>)
    {
        return 1;
    }
    else
    {
        return T::length();
    }
}

template <class T>
auto& Component(T& value, glm::length_t index) noexcept
{
    if constexpr (std::is_same_v<std::remove_const_t<T>, float>)
    {
        static_cast<void>(index);
        return value;
    }
    else
    {
        return value[index];
    }
}

// Slope of the segment that starts in the key.
template <CurveParamValue T>
double Secant(std::span<const CurveKey<T>> keys, std::size_t index, glm::length_t component) noexcept
{
    const double rise = static_cast<double>(Component(keys[index + 1].m_value, component))
        - static_cast<double>(Component(keys[index].m_value, component));
    return rise / (static_cast<double>(keys[index + 1].m_time) - static_cast<double>(keys[index].m_time));
}

template <CurveParamValue T>
void SetTangent(CurveKey<T>& key, glm::length_t component, double slope) noexcept
{
    Component(key.m_arriveTangent, component) = static_cast<float>(slope);
    Component(key.m_leaveTangent, component) = static_cast<float>(slope);
}

} // namespace

template <CurveParamValue T>
void CurveTangents<T>::ComputeSmooth(std::span<CurveKey<T>> keys) noexcept
{
    const std::span<const CurveKey<T>> values = keys;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        for (glm::length_t c = 0; c < ComponentCount<T>(); ++c)
        {
            double slope = 0.0;
            if (keys.size() > 1 && i == 0)
            {
                slope = Secant(values, 0, c);
            }
            else if (keys.size() > 1 && i + 1 == keys.size())
            {
                slope = Secant(values, i - 1, c);
            }
            else if (keys.size() > 1)
            {
                const double before = static_cast<double>(keys[i].m_time) - static_cast<double>(keys[i - 1].m_time);
                const double after = static_cast<double>(keys[i + 1].m_time) - static_cast<double>(keys[i].m_time);
                slope = (after * Secant(values, i - 1, c) + before * Secant(values, i, c)) / (before + after);
            }
            SetTangent(keys[i], c, slope);
        }
    }
}

template <CurveParamValue T>
void CurveTangents<T>::ComputeMonotone(std::span<CurveKey<T>> keys) noexcept
{
    const std::span<const CurveKey<T>> values = keys;
    const std::size_t count = keys.size();
    for (glm::length_t c = 0; c < ComponentCount<T>(); ++c)
    {
        // First estimate: the mean of both slopes, and zero at an extremum.
        for (std::size_t i = 0; i < count; ++i)
        {
            double slope = 0.0;
            if (count > 1)
            {
                const double before = Secant(values, i == 0 ? 0 : i - 1, c);
                const double after = Secant(values, i + 1 == count ? i - 1 : i, c);
                slope = before * after > 0.0 || i == 0 || i + 1 == count ? (before + after) * 0.5 : 0.0;
            }
            SetTangent(keys[i], c, slope);
        }

        // Fritsch-Carlson: bring both tangents of each segment into the circle of radius 3, where it is monotone.
        for (std::size_t i = 0; i + 1 < count; ++i)
        {
            const double secant = Secant(values, i, c);
            if (secant == 0.0)
            {
                SetTangent(keys[i], c, 0.0);
                SetTangent(keys[i + 1], c, 0.0);
                continue;
            }
            const double a = static_cast<double>(Component(keys[i].m_leaveTangent, c)) / secant;
            const double b = static_cast<double>(Component(keys[i + 1].m_arriveTangent, c)) / secant;
            const double squared = a * a + b * b;
            if (squared > 9.0)
            {
                const double scale = 3.0 / std::sqrt(squared);
                SetTangent(keys[i], c, scale * a * secant);
                SetTangent(keys[i + 1], c, scale * b * secant);
            }
        }
    }
}

template class CurveTangents<float>;
template class CurveTangents<glm::vec2>;
template class CurveTangents<glm::vec3>;
template class CurveTangents<glm::vec4>;

} // namespace reality::core
