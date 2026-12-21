#pragma once

#include <RealityCore/Math/Glm.h>

#include <type_traits>

namespace reality::core
{

// Axis-aligned bounding box. A value type: no ownership; copies are independent across threads.
// The member functions are defined in Aabb.cpp for the two instantiations below.
template <class T>
class BasicAabb
{
    static_assert(std::is_floating_point_v<T>);

public:
    using Vector = glm::vec<3, T, glm::defaultp>;

    // Empty box: contains nothing, and expanding it by X gives X.
    BasicAabb() noexcept;

    // Requires min <= max in every axis.
    BasicAabb(const Vector& min, const Vector& max) noexcept;

    // For an empty box: +infinity and -infinity.
    const Vector& GetMin() const noexcept { return m_min; }
    const Vector& GetMax() const noexcept { return m_max; }

    bool IsEmpty() const noexcept;

    // Center and half size. The box must not be empty.
    Vector GetCenter() const noexcept;
    Vector GetExtents() const noexcept;

    void Expand(const Vector& point) noexcept;
    void Expand(const BasicAabb& box) noexcept;

    // Boundaries are inclusive.
    bool Contains(const Vector& point) const noexcept;
    bool Intersects(const BasicAabb& box) const noexcept;

private:
    Vector m_min;
    Vector m_max;
};

extern template class BasicAabb<float>;
extern template class BasicAabb<double>;

// Local or origin-relative space.
using Aabb = BasicAabb<float>;

// Absolute world space.
using WorldAabb = BasicAabb<double>;

} // namespace reality::core
