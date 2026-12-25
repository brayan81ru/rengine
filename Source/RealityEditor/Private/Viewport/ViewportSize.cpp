#include <RealityEditor/Viewport/ViewportSize.h>

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

core::CVar<float> CVarInterval("sys.Editor.Viewport.ResizeInterval", 0.1f,
                               "Seconds between changes of the size of the scene while a separator is dragged.");

} // namespace

rhi::Extent2D ViewportSize::Update(rhi::Extent2D wanted, bool isResizing, float seconds)
{
    m_elapsed += std::max(seconds, 0.0f);
    const bool isFollowing = wanted.IsEmpty() || m_extent.IsEmpty() || !isResizing
        || m_elapsed >= CVarInterval.Get();
    if (isFollowing && wanted != m_extent)
    {
        m_extent = wanted.IsEmpty() ? rhi::Extent2D{} : wanted;
        m_elapsed = 0.0f;
    }
    return m_extent;
}

} // namespace reality::editor
