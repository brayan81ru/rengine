#include <RealityCore/CurveParams/ParameterCurve.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Curves/CubicBezier.h>
#include <RealityCore/Reflection/TypeBuilder.h>

#include "Curves/CurvePointMath.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

namespace reality::core
{
namespace
{

template <CurveParamValue T>
bool HasFiniteNumbers(const CurveKey<T>& key) noexcept
{
    return std::isfinite(key.m_time) && IsFinitePoint(key.m_value) && IsFinitePoint(key.m_arriveTangent)
        && IsFinitePoint(key.m_leaveTangent);
}

template <CurveParamValue T>
bool HasKnownInterpolation(const CurveKey<T>& key) noexcept
{
    return key.m_interpolation <= CurveInterpolation::Cubic;
}

// What SetKeys requires, for keys already in order.
template <CurveParamValue T>
bool AreValidKeys(const std::vector<CurveKey<T>>& keys) noexcept
{
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        if (!HasFiniteNumbers(keys[i]) || !HasKnownInterpolation(keys[i])
            || (i > 0 && !(keys[i - 1].m_time < keys[i].m_time)))
        {
            return false;
        }
    }
    return true;
}

// Number of keys with a time not greater than the given one. Own search: the result is in range even with the keys
// of a corrupt file, which the standard algorithms do not promise.
template <CurveParamValue T>
std::size_t CountUpTo(const std::vector<CurveKey<T>>& keys, double time) noexcept
{
    std::size_t low = 0;
    std::size_t high = keys.size();
    while (low < high)
    {
        const std::size_t middle = low + (high - low) / 2;
        if (static_cast<double>(keys[middle].m_time) <= time)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

template <CurveParamValue T>
T Hermite(const CurveKey<T>& from, const CurveKey<T>& to, double duration, double s) noexcept
{
    const auto component = [duration, s](float start, float leave, float end, float arrive)
    {
        return static_cast<float>(CubicBezier<double>::FromHermite(static_cast<double>(start),
                                                                   static_cast<double>(leave) * duration,
                                                                   static_cast<double>(end),
                                                                   static_cast<double>(arrive) * duration)
                                      .Evaluate(s));
    };

    if constexpr (std::is_same_v<T, float>)
    {
        return component(from.m_value, from.m_leaveTangent, to.m_value, to.m_arriveTangent);
    }
    else
    {
        T result(0.0f);
        for (glm::length_t i = 0; i < T::length(); ++i)
        {
            result[i] = component(from.m_value[i], from.m_leaveTangent[i], to.m_value[i], to.m_arriveTangent[i]);
        }
        return result;
    }
}

} // namespace

template <CurveParamValue T>
bool ParameterCurve<T>::SetKeys(std::vector<CurveKey<T>> keys)
{
    // NaN times would break the ordering that std::sort needs.
    if (!std::ranges::all_of(keys, [](const CurveKey<T>& key) { return HasFiniteNumbers(key); }))
    {
        return false;
    }
    std::ranges::sort(keys, {}, &CurveKey<T>::m_time);
    if (!AreValidKeys(keys))
    {
        return false;
    }
    m_keys = std::move(keys);
    return true;
}

template <CurveParamValue T>
bool ParameterCurve<T>::AddKey(const CurveKey<T>& key)
{
    if (!HasFiniteNumbers(key) || !HasKnownInterpolation(key))
    {
        return false;
    }
    const std::size_t after = CountUpTo(m_keys, static_cast<double>(key.m_time));
    if (after > 0 && m_keys[after - 1].m_time == key.m_time)
    {
        m_keys[after - 1] = key;
    }
    else
    {
        m_keys.insert(m_keys.begin() + static_cast<std::ptrdiff_t>(after), key);
    }
    return true;
}

template <CurveParamValue T>
void ParameterCurve<T>::RemoveKey(std::size_t index)
{
    if (index >= m_keys.size())
    {
        REALITY_ASSERT_MSG(index < m_keys.size(), "There is no key with that index");
        return;
    }
    m_keys.erase(m_keys.begin() + static_cast<std::ptrdiff_t>(index));
}

template <CurveParamValue T>
void ParameterCurve<T>::SetExtrapolation(CurveExtrapolation before, CurveExtrapolation after) noexcept
{
    m_before = before;
    m_after = after;
}

template <CurveParamValue T>
float ParameterCurve<T>::GetStartTime() const noexcept
{
    return m_keys.empty() ? 0.0f : m_keys.front().m_time;
}

template <CurveParamValue T>
float ParameterCurve<T>::GetEndTime() const noexcept
{
    return m_keys.empty() ? 0.0f : m_keys.back().m_time;
}

template <CurveParamValue T>
T ParameterCurve<T>::Evaluate(float time) const noexcept
{
    if (m_keys.empty())
    {
        return T(0.0f);
    }
    if (m_keys.size() == 1 || std::isnan(time))
    {
        return m_keys.front().m_value;
    }

    const double start = static_cast<double>(m_keys.front().m_time);
    const double end = static_cast<double>(m_keys.back().m_time);
    const double duration = end - start;
    double at = static_cast<double>(time);

    if (at < start || at > end)
    {
        const CurveExtrapolation mode = at < start ? m_before : m_after;
        const bool isPeriodic = mode == CurveExtrapolation::Repeat || mode == CurveExtrapolation::Mirror;
        if (!isPeriodic || !std::isfinite(at) || !(duration > 0.0))
        {
            return at < start ? m_keys.front().m_value : m_keys.back().m_value;
        }

        const double period = mode == CurveExtrapolation::Mirror ? duration * 2.0 : duration;
        double offset = std::fmod(at - start, period);
        offset = offset < 0.0 ? offset + period : offset;
        offset = offset > duration ? period - offset : offset;
        at = start + offset;
    }

    const std::size_t after = CountUpTo(m_keys, at);
    if (after == 0)
    {
        return m_keys.front().m_value;
    }
    const CurveKey<T>& from = m_keys[after - 1];
    if (after == m_keys.size() || static_cast<double>(from.m_time) == at
        || from.m_interpolation == CurveInterpolation::Constant)
    {
        return from.m_value;
    }

    const CurveKey<T>& to = m_keys[after];
    const double length = static_cast<double>(to.m_time) - static_cast<double>(from.m_time);
    const double s = (at - static_cast<double>(from.m_time)) / length;
    if (from.m_interpolation == CurveInterpolation::Cubic)
    {
        return Hermite(from, to, length, s);
    }
    return ExactLerp(from.m_value, to.m_value, static_cast<float>(s));
}

template <CurveParamValue T>
bool ParameterCurve<T>::IsValid() const noexcept
{
    return AreValidKeys(m_keys);
}

template <CurveParamValue T>
void ParameterCurve<T>::RegisterType(TypeRegistry& registry, std::string_view keyName, std::string_view curveName)
{
    TypeBuilder<CurveKey<T>>(registry, keyName)
        .template Property<&CurveKey<T>::m_time>("Time")
        .template Property<&CurveKey<T>::m_value>("Value")
        .template Property<&CurveKey<T>::m_arriveTangent>("ArriveTangent")
        .template Property<&CurveKey<T>::m_leaveTangent>("LeaveTangent")
        .template Property<&CurveKey<T>::m_interpolation>("Interpolation");

    TypeBuilder<ParameterCurve>(registry, curveName)
        .template Property<&ParameterCurve::m_keys>("Keys")
        .template Property<&ParameterCurve::m_before>("Before")
        .template Property<&ParameterCurve::m_after>("After");
}

template class ParameterCurve<float>;
template class ParameterCurve<glm::vec2>;
template class ParameterCurve<glm::vec3>;
template class ParameterCurve<glm::vec4>;

} // namespace reality::core
