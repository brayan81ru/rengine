#include <RealityEditor/NodeGraph/GraphViewTransform.h>

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <cmath>

namespace reality::editor
{
namespace
{

core::CVar<float> CVarMinZoom("sys.Editor.Graph.MinZoom", 0.1f, "The farthest view of a node graph, in pixels per unit.",
                              core::CVarFlags::None, {.m_min = 0.02, .m_max = 1.0});
core::CVar<float> CVarMaxZoom("sys.Editor.Graph.MaxZoom", 2.2f, "The closest view of a node graph, in pixels per unit.",
                              core::CVarFlags::None, {.m_min = 1.0, .m_max = 8.0});

constexpr float kWheelStep = 1.12f;
constexpr float kFrameMargin = 48.0f; // Pixels around what is framed.

float Clamp(float zoom) noexcept
{
    const float low = CVarMinZoom.Get();
    return std::clamp(zoom, low, std::max(CVarMaxZoom.Get(), low));
}

} // namespace

glm::vec2 GraphViewTransform::ToScreen(const glm::vec2& canvas) const noexcept
{
    return m_area.m_min + (canvas - m_origin) * m_zoom;
}

glm::vec2 GraphViewTransform::ToCanvas(const glm::vec2& screen) const noexcept
{
    return m_origin + (screen - m_area.m_min) / m_zoom;
}

GraphRect GraphViewTransform::GetVisible() const noexcept
{
    return {ToCanvas(m_area.m_min), ToCanvas(m_area.m_max)};
}

void GraphViewTransform::Pan(const glm::vec2& pixels) noexcept
{
    m_origin -= pixels / m_zoom;
}

void GraphViewTransform::ZoomAt(const glm::vec2& screen, float steps) noexcept
{
    const glm::vec2 point = ToCanvas(screen);
    m_zoom = Clamp(m_zoom * std::pow(kWheelStep, steps));
    m_origin = point - (screen - m_area.m_min) / m_zoom;
}

void GraphViewTransform::Frame(const GraphRect& canvas, float maxZoom, float coveredWidth) noexcept
{
    const glm::vec2 room =
        glm::max(m_area.GetSize() - glm::vec2(2.0f * kFrameMargin + coveredWidth, 2.0f * kFrameMargin), glm::vec2(1.0f));
    const glm::vec2 size = glm::max(canvas.GetSize(), glm::vec2(1.0f));
    m_zoom = Clamp(std::min({room.x / size.x, room.y / size.y, maxZoom}));
    CenterOn(canvas.GetCenter() - glm::vec2(coveredWidth * 0.5f / m_zoom, 0.0f));
}

void GraphViewTransform::CenterOn(const glm::vec2& canvas) noexcept
{
    m_origin = canvas - m_area.GetSize() * 0.5f / m_zoom;
}

} // namespace reality::editor
