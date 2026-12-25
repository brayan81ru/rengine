#include <RealityEditor/Viewport/SceneViewport.h>

#include <RealityEditor/Viewport/EditorCameraController.h>
#include <RealityEditor/Viewport/IViewportTool.h>
#include <RealityEditor/Viewport/ViewportToolFrame.h>
#include <RealityEditor/Viewport/ViewportLayout.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Panels/PanelHost.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEngine/ImGui/ImGuiImages.h>
#include <RealityEngine/Stats/FrameStats.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr float kTabPadding = 12.0f;
constexpr float kTabHeight = 28.0f;
constexpr float kOverlayMargin = 8.0f;
constexpr float kAxisRadius = 26.0f;

core::CVar<bool> CVarShowStatistics("sys.Editor.Viewport.ShowStatistics", true,
                                    "Frames per second, entities and selection over the scene.");
core::CVar<bool> CVarShowProfiler("sys.Editor.Viewport.ShowProfiler", false, "Frame timings over the scene.");

// Text over the scene, on a dark backdrop. Returns the height used.
float OverlayText(ImDrawList& drawList, const ImVec2& position, const char* text)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const ImVec2 size = ImGui::CalcTextSize(text);
    const float pad = ImGui::GetStyle().FramePadding.x;
    drawList.AddRectFilled(position, ImVec2(position.x + size.x + pad * 2.0f, position.y + size.y + pad),
                           ImGui::GetColorU32(ImVec4(0.0f, 0.0f, 0.0f, 0.45f)), ImGui::GetStyle().FrameRounding);
    drawList.AddText(ImVec2(position.x + pad, position.y + pad * 0.5f), ImGui::GetColorU32(palette.overlayText), text);
    return size.y + pad;
}

// The tripod of the previous editor: each axis of the world as the camera sees it, the far ones first.
void DrawAxes(ImDrawList& drawList, const EditorCamera& camera, const ImVec2& center, float radius)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const glm::dvec3 right = camera.GetRight();
    const glm::dvec3 up = camera.GetUp();
    const glm::dvec3 forward = camera.GetForward();
    std::array<int, 3> order{0, 1, 2};
    std::ranges::sort(order, [&forward](int a, int b) { return forward[a] > forward[b]; });
    const ImVec4 colors[] = {palette.axisX, palette.axisY, palette.axisZ};
    constexpr const char* kLabels[] = {"X", "Y", "Z"};
    const ImU32 shadow = ImGui::GetColorU32(palette.overlayShadow);
    for (const int axis : order)
    {
        const ImVec2 offset(static_cast<float>(right[axis]), static_cast<float>(-up[axis]));
        const ImVec2 end(center.x + offset.x * radius, center.y + offset.y * radius);
        const ImU32 color = ImGui::GetColorU32(colors[axis]);
        drawList.AddLine(ImVec2(center.x + 1.0f, center.y + 1.0f), ImVec2(end.x + 1.0f, end.y + 1.0f), shadow, 2.0f);
        drawList.AddLine(center, end, color, 2.0f);
        const ImVec2 size = ImGui::CalcTextSize(kLabels[axis]);
        const ImVec2 label(end.x + offset.x * size.y * 0.65f - size.x * 0.5f,
                           end.y + offset.y * size.y * 0.65f - size.y * 0.5f);
        drawList.AddText(ImVec2(label.x + 1.0f, label.y + 1.0f), shadow, kLabels[axis]);
        drawList.AddText(label, color, kLabels[axis]);
    }
}

void DrawOverlay(ImDrawList& drawList, const SceneViewport::Frame& frame, const EditorCamera& camera,
                 const ImVec2& position, const ImVec2& size)
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    const float margin = kOverlayMargin * scale;
    const float radius = kAxisRadius * scale;
    DrawAxes(drawList, camera, ImVec2(position.x + size.x - radius * 2.0f, position.y + radius * 2.0f), radius);
    const float fps = frame.frameSeconds > 0.0f ? 1.0f / frame.frameSeconds : 0.0f;
    char text[128];
    if (CVarShowStatistics.Get())
    {
        std::snprintf(text, sizeof(text), "%.0f FPS  |  %zu entities  |  %zu selection", static_cast<double>(fps),
                      frame.entityCount, frame.selectionCount);
        const float height = ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.x;
        OverlayText(drawList, ImVec2(position.x + margin, position.y + size.y - height - margin), text);
    }
    if (!CVarShowProfiler.Get() || frame.stats == nullptr)
    {
        return;
    }
    const renderer::SceneRendererStats& scene = frame.stats->scene;
    ImVec2 line(position.x + margin, position.y + margin);
    std::snprintf(text, sizeof(text), "Frame %.2f ms (%.0f FPS)",
                  static_cast<double>(frame.frameSeconds * 1000.0f), static_cast<double>(fps));
    line.y += OverlayText(drawList, line, text);
    std::snprintf(text, sizeof(text), "Render thread %.2f ms", static_cast<double>(frame.stats->renderMilliseconds));
    line.y += OverlayText(drawList, line, text);
    std::snprintf(text, sizeof(text), "Draw calls %u  |  Triangles %llu", scene.draws,
                  static_cast<unsigned long long>(scene.triangles));
    line.y += OverlayText(drawList, line, text);
    OverlayText(drawList, line, scene.isSunShadowRayTraced ? "Sun shadows: ray traced" : "Sun shadows: cascades");
}

ImVec2 Add(const ImVec2& a, const ImVec2& b) noexcept
{
    return ImVec2(a.x + b.x, a.y + b.y);
}

void Fill(ImDrawList& drawList, const ViewportLayout::Rect& rect, const ImVec4& color)
{
    drawList.AddRectFilled(rect.position, Add(rect.position, rect.size), ImGui::GetColorU32(color));
}

// The tab of the scene, which cannot be closed.
void DrawTab(const ViewportLayout::Rect& rect, std::string_view title, bool isModified)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float scale = theme.GetScale();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    Fill(drawList, rect, palette.panelAltBg);

    const editorui::FontScope font(editorui::FontRole::Strong);
    char text[128];
    std::snprintf(text, sizeof(text), "%.*s%s", static_cast<int>(title.size()), title.data(), isModified ? " *" : "");
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const float icon = ImGui::GetFontSize();
    const float padding = kTabPadding * scale;
    const ImVec2 min = rect.position;
    const ImVec2 max(min.x + padding * 2.5f + icon + textSize.x, min.y + rect.size.y);
    drawList.AddRectFilled(min, max, ImGui::GetColorU32(palette.panelBg), theme.GetMetrics().tabRounding,
                           ImDrawFlags_RoundCornersTop);
    drawList.AddLine(ImVec2(min.x, min.y + scale * 0.5f), ImVec2(max.x, min.y + scale * 0.5f),
                     ImGui::GetColorU32(palette.accentHovered), theme.GetMetrics().tabOverlineSize);
    editorui::DrawIcon(drawList, editorui::Icon::Scene, ImVec2(min.x + padding, min.y + (rect.size.y - icon) * 0.5f),
                       icon, ImGui::GetColorU32(palette.iconTint));
    drawList.AddText(ImVec2(min.x + padding * 1.5f + icon, min.y + (rect.size.y - textSize.y) * 0.5f),
                     ImGui::GetColorU32(palette.text), text);
}

// A row of buttons as a child window, so that its widgets are clipped to it.
void DrawRow(const char* id, const ViewportLayout::Rect& rect, const std::function<void()>& draw)
{
    if (rect.size.x < 1.0f || rect.size.y < 1.0f)
    {
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    Fill(*ImGui::GetWindowDrawList(), rect, palette.toolbarBg);
    ImGui::SetCursorScreenPos(rect.position);
    if (ImGui::BeginChild(id, rect.size, ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav))
    {
        draw();
    }
    ImGui::EndChild();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(rect.position.x, rect.position.y + rect.size.y - 1.0f),
                                        ImVec2(rect.position.x + rect.size.x, rect.position.y + rect.size.y - 1.0f),
                                        ImGui::GetColorU32(palette.border));
}

} // namespace

SceneViewport::SceneViewport(engine::ImGuiImages& images, core::InputSystem& input, core::CVarRegistry& cvars)
    : m_input(input)
    , m_toolbar(cvars)
    , m_image(images.Reserve())
{
}

void SceneViewport::Draw(const editorui::PanelHost& panels, const Frame& frame)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const float scale = theme.GetScale();
    const float rowHeight = theme.GetMetrics().toolbarHeight + 4.0f * scale;
    const float inset = frame.topInset;
    const ImVec2 areaPosition(panels.GetCentralPosition().x, panels.GetCentralPosition().y + inset);
    const ImVec2 areaSize(panels.GetCentralSize().x, std::max(panels.GetCentralSize().y - inset, 1.0f));
    const ViewportLayout layout =
        ViewportLayout::Compute(areaPosition, areaSize, inset > 0.0f ? 0.0f : kTabHeight * scale, 0.0f, rowHeight);

    ImGui::SetNextWindowPos(areaPosition);
    ImGui::SetNextWindowSize(areaSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoBringToFrontOnFocus
        | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::Begin("###SceneViewport", nullptr, kFlags);
    ImGui::PopStyleVar(3);
    m_isFocused = ImGui::IsWindowFocused();

    if (inset <= 0.0f)
    {
        DrawTab(layout.tabs, frame.title, frame.isModified);
    }
    DrawRow("##Toolbar", layout.toolbar, [this] { m_toolbar.Draw(); });

    m_contentPosition = layout.content.position;
    m_contentSize = layout.content.size;
    const ImVec2 density = ImGui::GetIO().DisplayFramebufferScale;
    const rhi::Extent2D wanted{
        static_cast<std::uint32_t>(std::max(std::round(m_contentSize.x * density.x), 0.0f)),
        static_cast<std::uint32_t>(std::max(std::round(m_contentSize.y * density.y), 0.0f))};
    m_size.Update(wanted, panels.IsResizing(), frame.seconds);

    bool isHovered = false;
    bool isToolUsingMouse = false;
    // Before the image: the tools and the axes use the camera of this frame.
    const auto moveCamera = [this, &frame](bool hovered) {
        if (frame.isInputBlocked)
        {
            m_input.Cancel();
            return;
        }
        const CameraInput input = m_input.Update(hovered, m_isToolUsingMouse);
        EditorCameraController::Update(m_camera, input, static_cast<double>(frame.seconds),
                                       static_cast<double>(m_contentSize.y));
    };
    if (m_contentSize.x >= 1.0f && m_contentSize.y >= 1.0f)
    {
        ImGui::SetCursorScreenPos(m_contentPosition);
        ImGui::InvisibleButton("##Scene", m_contentSize,
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight
                                   | ImGuiButtonFlags_MouseButtonMiddle);
        isHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && !panels.IsResizing();
        ImGui::SetItemKeyOwner(ImGuiMod_Alt); // Alt must not open the menus.
        if (m_drop && ImGui::BeginDragDropTarget())
        {
            m_drop();
            ImGui::EndDragDropTarget();
        }
        moveCamera(isHovered);
        const ImVec2 end = Add(m_contentPosition, m_contentSize);
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        if (!m_size.Get().IsEmpty())
        {
            drawList.AddImage(static_cast<ImTextureID>(m_image), m_contentPosition, end);
        }
        if (!m_tools.empty())
        {
            const ViewportProjection projection(m_camera, m_contentPosition, m_contentSize);
            const bool isInterrupted = frame.isInputBlocked || ImGui::GetIO().AppFocusLost;
            const bool isFree = isHovered && !isInterrupted && m_input.GetGesture() == CameraGesture::None
                && !ImGui::GetIO().KeyAlt;
            const int count = static_cast<int>(m_tools.size());
            drawList.PushClipRect(m_contentPosition, end, true);
            // A channel for each, so that the first tool is drawn on top.
            drawList.ChannelsSplit(count);
            for (int i = 0; i < count; ++i)
            {
                drawList.ChannelsSetCurrent(count - 1 - i);
                const ViewportToolFrame tool{.projection = projection,
                                             .drawList = drawList,
                                             .canStart = isFree && !isToolUsingMouse,
                                             .isInterrupted = isInterrupted};
                isToolUsingMouse = m_tools[static_cast<std::size_t>(i)]->Update(tool) || isToolUsingMouse;
            }
            drawList.ChannelsMerge();
            drawList.PopClipRect();
        }
        DrawOverlay(drawList, frame, m_camera, m_contentPosition, m_contentSize);
        if (!frame.message.empty())
        {
            const char* begin = frame.message.data();
            const ImVec2 size = ImGui::CalcTextSize(begin, begin + frame.message.size());
            const ImVec2 position(m_contentPosition.x + (m_contentSize.x - size.x) * 0.5f,
                                  m_contentPosition.y + (m_contentSize.y - size.y) * 0.5f);
            drawList.AddText(Add(position, ImVec2(scale, scale)),
                             ImGui::GetColorU32(theme.GetPalette().overlayShadow), begin, begin + frame.message.size());
            drawList.AddText(position, ImGui::GetColorU32(theme.GetPalette().overlayText), begin,
                             begin + frame.message.size());
        }
    }
    else
    {
        moveCamera(false);
    }
    ImGui::End();
    m_isToolUsingMouse = isToolUsingMouse;
}

void SceneViewport::Suspend()
{
    m_input.Cancel();
    m_isToolUsingMouse = false;
    m_isFocused = false;
}

} // namespace reality::editor
