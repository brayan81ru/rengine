#pragma once

#include <RealityCore/Tween/Easing.h>

#include <functional>

namespace reality::core
{

// What a ValueTween animates.
template <class T>
struct ValueTweenDesc
{
    // Receives each value. Required. It must not refer to something that may be destroyed before the tween ends:
    // capture a handle and check it, or cancel the tween.
    std::function<void(const T& value)> m_set = {};

    T m_from{};
    T m_to{};

    // If given, it replaces m_from with the value at the moment in which the tween starts, for instance where the
    // previous tween of the sequence left it.
    std::function<T()> m_getFrom = {};

    Easing m_easing = Easing::Linear;

    // If given, it replaces m_easing: a ParameterCurve, for instance. From [0, 1] to any amount, where 0 is m_from and
    // 1 is m_to. It decides where the tween ends: at m_to only if it returns 1 for 1.
    std::function<double(double fraction)> m_customEasing = {};
};

} // namespace reality::core
