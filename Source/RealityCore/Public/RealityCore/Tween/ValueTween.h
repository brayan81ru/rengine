#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Tween/EasingFunctions.h>
#include <RealityCore/Tween/ITweenTrack.h>
#include <RealityCore/Tween/TweenInterpolator.h>
#include <RealityCore/Tween/ValueTweenDesc.h>

#include <utility>

namespace reality::core
{

// Moves a value from one point to another. The ends are exactly the given values, without rounding.
//
// Ownership and threads: those of ITweenTrack. It owns the functions of its description.
template <class T>
class ValueTween final : public ITweenTrack
{
public:
    explicit ValueTween(ValueTweenDesc<T> desc)
        : m_desc(std::move(desc))
    {
        REALITY_ASSERT_MSG(static_cast<bool>(m_desc.m_set), "A tween needs a function that receives the value");
    }

    void Start() override
    {
        if (m_desc.m_getFrom)
        {
            m_desc.m_from = m_desc.m_getFrom();
        }
    }

    void Apply(double fraction) override
    {
        if (!m_desc.m_set)
        {
            return;
        }
        const double amount = m_desc.m_customEasing ? m_desc.m_customEasing(fraction)
                                                    : EasingFunctions::Evaluate(m_desc.m_easing, fraction);
        if (amount == 0.0)
        {
            m_desc.m_set(m_desc.m_from);
        }
        else if (amount == 1.0)
        {
            m_desc.m_set(m_desc.m_to);
        }
        else
        {
            m_desc.m_set(TweenInterpolator<T>::Interpolate(m_desc.m_from, m_desc.m_to, amount));
        }
    }

private:
    ValueTweenDesc<T> m_desc;
};

} // namespace reality::core
