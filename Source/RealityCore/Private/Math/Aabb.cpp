#include <RealityCore/Math/Aabb.h>

#include <RealityCore/Assert/Assert.h>

#include <limits>

namespace reality::core
{

template <class T>
BasicAabb<T>::BasicAabb() noexcept
    : m_min(std::numeric_limits<T>::infinity())
    , m_max(-std::numeric_limits<T>::infinity())
{
}

template <class T>
BasicAabb<T>::BasicAabb(const Vector& min, const Vector& max) noexcept
    : m_min(min)
    , m_max(max)
{
    REALITY_ASSERT(min.x <= max.x && min.y <= max.y && min.z <= max.z);
}

template <class T>
bool BasicAabb<T>::IsEmpty() const noexcept
{
    return m_min.x > m_max.x || m_min.y > m_max.y || m_min.z > m_max.z;
}

template <class T>
typename BasicAabb<T>::Vector BasicAabb<T>::GetCenter() const noexcept
{
    REALITY_ASSERT(!IsEmpty());
    return (m_min + m_max) * static_cast<T>(0.5);
}

template <class T>
typename BasicAabb<T>::Vector BasicAabb<T>::GetExtents() const noexcept
{
    REALITY_ASSERT(!IsEmpty());
    return (m_max - m_min) * static_cast<T>(0.5);
}

template <class T>
void BasicAabb<T>::Expand(const Vector& point) noexcept
{
    m_min = glm::min(m_min, point);
    m_max = glm::max(m_max, point);
}

template <class T>
void BasicAabb<T>::Expand(const BasicAabb& box) noexcept
{
    // The infinities of an empty box are neutral elements of min and max.
    m_min = glm::min(m_min, box.m_min);
    m_max = glm::max(m_max, box.m_max);
}

template <class T>
bool BasicAabb<T>::Contains(const Vector& point) const noexcept
{
    return point.x >= m_min.x && point.x <= m_max.x && point.y >= m_min.y && point.y <= m_max.y
        && point.z >= m_min.z && point.z <= m_max.z;
}

template <class T>
bool BasicAabb<T>::Intersects(const BasicAabb& box) const noexcept
{
    return m_min.x <= box.m_max.x && m_max.x >= box.m_min.x && m_min.y <= box.m_max.y
        && m_max.y >= box.m_min.y && m_min.z <= box.m_max.z && m_max.z >= box.m_min.z;
}

template class BasicAabb<float>;
template class BasicAabb<double>;

} // namespace reality::core
