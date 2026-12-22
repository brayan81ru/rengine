#include <RealityCore/DebugDraw/DebugDrawQueue.h>

#include "DebugDraw/DebugFinite.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reality::core
{
namespace
{

CVar<std::int32_t> CVarMaxPrimitives("r.DebugDraw.MaxPrimitives", 262144,
                                     "Debug lines plus triangles held at once; the rest is dropped. At least 0.");

bool IsValid(const DebugLine& line) noexcept
{
    return IsFinite(line.m_start) && IsFinite(line.m_end);
}

bool IsValid(const DebugTriangle& triangle) noexcept
{
    return IsFinite(triangle.m_a) && IsFinite(triangle.m_b) && IsFinite(triangle.m_c);
}

// False if at least one did not fit. count: lines plus triangles already held.
template <class T>
bool Append(std::vector<T>& target, std::span<const T> primitives, std::size_t count)
{
    const auto limit = static_cast<std::size_t>(std::max<std::int32_t>(CVarMaxPrimitives.Get(), 0));
    for (const T& primitive : primitives)
    {
        if (!IsValid(primitive))
        {
            continue;
        }
        if (count >= limit)
        {
            return false;
        }
        target.push_back(primitive);
        ++count;
    }
    return true;
}

template <class T>
void Age(std::vector<T>& primitives, float seconds)
{
    for (T& primitive : primitives)
    {
        primitive.m_style.m_duration -= seconds;
    }
    // Written this way so that a duration that is not a number does not stay forever.
    std::erase_if(primitives, [](const T& primitive) { return !(primitive.m_style.m_duration > 0.0f); });
}

} // namespace

void DebugDrawQueue::AddLines(std::span<const DebugLine> lines)
{
    if (!Append(m_data.m_lines, lines, m_data.m_lines.size() + m_data.m_triangles.size()) && !m_isOverflowLogged)
    {
        m_isOverflowLogged = true;
        REALITY_LOG(LogCore, Warning, "Debug primitives dropped: over r.DebugDraw.MaxPrimitives");
    }
}

void DebugDrawQueue::AddTriangles(std::span<const DebugTriangle> triangles)
{
    if (!Append(m_data.m_triangles, triangles, m_data.m_lines.size() + m_data.m_triangles.size())
        && !m_isOverflowLogged)
    {
        m_isOverflowLogged = true;
        REALITY_LOG(LogCore, Warning, "Debug primitives dropped: over r.DebugDraw.MaxPrimitives");
    }
}

void DebugDrawQueue::Advance(float seconds)
{
    REALITY_ASSERT(seconds >= 0.0f);
    Age(m_data.m_lines, seconds);
    Age(m_data.m_triangles, seconds);
}

void DebugDrawQueue::CopyTo(DebugDrawData& data) const
{
    data.m_lines.insert(data.m_lines.end(), m_data.m_lines.begin(), m_data.m_lines.end());
    data.m_triangles.insert(data.m_triangles.end(), m_data.m_triangles.begin(), m_data.m_triangles.end());
}

} // namespace reality::core
