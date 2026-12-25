#include <RealityEditor/Viewport/SelectionTool.h>

#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/SceneBounds.h>
#include <RealityEditor/Viewport/SceneIconTool.h>
#include <RealityEditor/Viewport/ViewportToolFrame.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace reality::editor
{

SelectionTool::SelectionTool(SceneEditState& state, PickMeshes* meshes, const SceneIconTool* icons) noexcept
    : m_state(state)
    , m_icons(icons)
    , m_picker(state.GetScene(), meshes)
{
}

bool SelectionTool::Update(const ViewportToolFrame& frame)
{
    const ImGuiIO& io = ImGui::GetIO();
    bool wantsMouse = m_isPressed;
    if (frame.isInterrupted)
    {
        m_isPressed = false;
        m_isDragging = false;
        m_picker.Cancel();
        return false;
    }
    if (frame.canStart && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        m_isPressed = true;
        m_isDragging = false;
        m_start = io.MousePos;
        wantsMouse = true;
    }
    if (m_isPressed)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            m_isPressed = false;
            m_isDragging = false;
            return true;
        }
        const float distance = std::hypot(io.MousePos.x - m_start.x, io.MousePos.y - m_start.y);
        m_isDragging = m_isDragging || distance > io.MouseDragThreshold;
        if (m_isDragging)
        {
            const ImVec2 min(std::min(m_start.x, io.MousePos.x), std::min(m_start.y, io.MousePos.y));
            const ImVec2 max(std::max(m_start.x, io.MousePos.x), std::max(m_start.y, io.MousePos.y));
            const ImVec4 accent = editorui::EditorTheme::Get().GetPalette().accent;
            frame.drawList.AddRectFilled(min, max, ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.08f)));
            frame.drawList.AddRect(min, max, ImGui::GetColorU32(accent), 0.0f, 0, 1.5f);
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            const bool isAdditive = io.KeyCtrl || io.KeyShift;
            if (m_isDragging)
            {
                m_isAdditive = isAdditive;
                SelectRectangle(frame, io.MousePos);
            }
            else
            {
                m_isAdditive = isAdditive;
                m_picker.Request(frame.projection.GetRay(io.MousePos));
            }
            m_isPressed = false;
            m_isDragging = false;
        }
    }
    if (const std::optional<PickHit> hit = m_picker.Poll())
    {
        Selection& selection = m_state.GetSelection();
        if (hit->m_entity.m_value != 0)
        {
            if (m_isAdditive)
            {
                selection.Toggle(hit->m_entity);
            }
            else
            {
                selection.Select(hit->m_entity);
            }
        }
        else if (!m_isAdditive)
        {
            selection.Clear();
        }
    }
    return wantsMouse;
}

void SelectionTool::SelectRectangle(const ViewportToolFrame& frame, const ImVec2& end)
{
    const ImVec2 min(std::min(m_start.x, end.x), std::min(m_start.y, end.y));
    const ImVec2 max(std::max(m_start.x, end.x), std::max(m_start.y, end.y));
    IEditedScene& scene = m_state.GetScene();
    const engine::SceneContext context = scene.GetContext();
    std::vector<engine::SceneEntityId> picked;
    for (const engine::Entity entity : context.world.GetRegistry().view<engine::MeshComponent>())
    {
        if (!context.world.GetRegistry().get<engine::MeshComponent>(entity).m_isVisible)
        {
            continue;
        }
        const core::WorldAabb box = SceneBounds::Get(scene, entity);
        if (box.IsEmpty())
        {
            continue;
        }
        ImVec2 low(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
        ImVec2 high(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
        for (int corner = 0; corner < 8; ++corner)
        {
            const glm::dvec3 point((corner & 1) != 0 ? box.GetMax().x : box.GetMin().x,
                                   (corner & 2) != 0 ? box.GetMax().y : box.GetMin().y,
                                   (corner & 4) != 0 ? box.GetMax().z : box.GetMin().z);
            if (const std::optional<ImVec2> screen = frame.projection.ToScreen(point))
            {
                low = ImVec2(std::min(low.x, screen->x), std::min(low.y, screen->y));
                high = ImVec2(std::max(high.x, screen->x), std::max(high.y, screen->y));
            }
        }
        if (high.x >= min.x && low.x <= max.x && high.y >= min.y && low.y <= max.y)
        {
            picked.push_back(context.ids.GetOrCreate(entity));
        }
    }
    if (m_icons != nullptr)
    {
        for (const SceneIconTool::ScreenIcon& icon : m_icons->GetIcons())
        {
            if (icon.center.x >= min.x && icon.center.x <= max.x && icon.center.y >= min.y && icon.center.y <= max.y)
            {
                picked.push_back(icon.entity);
            }
        }
    }
    m_state.GetSelection().Set(picked, m_isAdditive);
}

} // namespace reality::editor
