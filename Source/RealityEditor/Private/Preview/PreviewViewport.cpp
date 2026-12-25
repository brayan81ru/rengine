#include <RealityEditor/Assets/AssetDrag.h>
#include <RealityEditor/Preview/PreviewViewport.h>

#include <RealityEditor/Preview/PreviewStage.h>

#include "../Viewport/DebugViewNames.h"

#include <RealityCore/Formats/MeshFormat.h>
#include <RealityEditor/Viewport/EditorCameraController.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/ImGui/ImGuiImages.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>

namespace reality::editor
{
namespace
{

// The first side from which an asset is seen, as in the previous editor.
constexpr double kYaw = -35.0;
constexpr double kPitch = -18.0;
constexpr double kDistanceByRadius = 3.6;

constexpr const char* kShapes[] = {"Sphere", "Cube", "Plane", "Capsule"};
static_assert(std::size(kShapes) == static_cast<std::size_t>(PreviewShape::Count));

// The controls of the PreviewSettings.
void DrawRow(PreviewStage& stage, int lodCount, bool isCompact)
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    PreviewSettings settings = stage.GetSettings();
    const auto next = [](const char* label) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", label);
        ImGui::SameLine();
    };
    if (stage.IsMaterial())
    {
        int shape = static_cast<int>(settings.m_shape);
        ImGui::SetNextItemWidth(100.0f * scale);
        ImGui::Combo("##Shape", &shape, kShapes, static_cast<int>(std::size(kShapes)));
        settings.m_shape = static_cast<PreviewShape>(shape);
    }
    else
    {
        int lod = settings.m_forcedLod.value_or(-1);
        ImGui::SetNextItemWidth(100.0f * scale);
        const int last = (lodCount > 0 ? lodCount : static_cast<int>(core::MeshFormat::kMaxLodCount)) - 1;
        lod = std::min(lod, last);
        ImGui::SliderInt("##Lod", &lod, -1, last, lod < 0 ? "Auto LOD" : "LOD %d");
        settings.m_forcedLod = lod < 0 ? std::nullopt : std::optional<std::int32_t>(lod);
        ImGui::SameLine();
        const auto view = static_cast<std::size_t>(settings.m_debugView.value_or(renderer::SceneDebugView::None));
        ImGui::SetNextItemWidth(140.0f * scale);
        if (ImGui::BeginCombo("##View", kDebugViewNames[view], ImGuiComboFlags_HeightLarge))
        {
            for (std::size_t i = 0; i < kDebugViewNames.size(); ++i)
            {
                if (ImGui::Selectable(kDebugViewNames[i], i == view))
                {
                    settings.m_debugView = static_cast<renderer::SceneDebugView>(i);
                }
            }
            ImGui::EndCombo();
        }
    }
    ImGui::SameLine();
    ImGui::Checkbox("Sun", &settings.m_isSunVisible);
    if (isCompact)
    {
        stage.SetSettings(settings);
        return;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Ground", &settings.m_isGroundVisible);
    next("Light");
    ImGui::SetNextItemWidth(70.0f * scale);
    ImGui::DragFloat("##Yaw", &settings.m_lightYaw, 0.5f, -360.0f, 360.0f, "%.0f\xC2\xB0");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70.0f * scale);
    ImGui::DragFloat("##Pitch", &settings.m_lightPitch, 0.5f, -90.0f, 0.0f, "%.0f\xC2\xB0",
                     ImGuiSliderFlags_AlwaysClamp);
    next("Exposure");
    ImGui::SetNextItemWidth(100.0f * scale);
    ImGui::SliderFloat("##Exposure", &settings.m_exposureStops, -5.0f, 5.0f, "%+.1f");
    stage.SetSettings(settings);
}

} // namespace

PreviewViewport::PreviewViewport(engine::ImGuiImages& images, core::InputSystem& input)
    : m_input(input, ViewportControls::Asset)
    , m_image(images.Reserve())
{
}

void PreviewViewport::Draw(PreviewStage& stage, const Frame& frame)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const float scale = editorui::EditorTheme::Get().GetScale();
    const float margin = 8.0f * scale;
    const float row = std::min(ImGui::GetFrameHeight() + margin, frame.area.size.y);

    ImGui::SetCursorScreenPos(frame.area.position);
    if (ImGui::BeginChild("##PreviewSettings", ImVec2(frame.area.size.x, row), ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav))
    {
        ImGui::SetCursorScreenPos(ImVec2(frame.area.position.x + margin, frame.area.position.y + margin * 0.5f));
        DrawRow(stage, frame.lodCount, frame.isCompact);
    }
    ImGui::EndChild();

    const ImVec2 position(frame.area.position.x, frame.area.position.y + row);
    const ImVec2 size(frame.area.size.x, std::max(frame.area.size.y - row, 0.0f));
    const ImVec2 density = ImGui::GetIO().DisplayFramebufferScale;
    m_size.Update({static_cast<std::uint32_t>(std::max(std::round(size.x * density.x), 0.0f)),
                   static_cast<std::uint32_t>(std::max(std::round(size.y * density.y), 0.0f))},
                  frame.isResizing, frame.seconds);
    m_isFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    m_camera.SetOptics(stage.GetOptics());
    if (size.x < 1.0f || size.y < 1.0f)
    {
        m_input.Cancel();
        return;
    }
    ImGui::SetCursorScreenPos(position);
    ImGui::InvisibleButton("##Preview", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight
                               | ImGuiButtonFlags_MouseButtonMiddle);
    const bool isHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && !frame.isResizing;
    ImGui::SetItemKeyOwner(ImGuiMod_Alt); // Alt must not open the menus.
    if (ImGui::BeginDragDropTarget())
    {
        if (AssetDrag::Get() != nullptr)
        {
            AssetDrag::Reject("a preview takes no drops: use the fields of its details", true);
        }
        ImGui::EndDragDropTarget();
    }
    if (frame.isInputBlocked)
    {
        m_input.Cancel();
    }
    else
    {
        const CameraInput input = m_input.Update(isHovered);
        EditorCameraController::Update(m_camera, input, static_cast<double>(frame.seconds),
                                       static_cast<double>(size.y));
        if ((isHovered || m_isFocused) && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false))
        {
            FrameAsset(stage.GetBounds());
        }
    }

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 end(position.x + size.x, position.y + size.y);
    if (!m_size.Get().IsEmpty())
    {
        drawList.AddImage(static_cast<ImTextureID>(m_image), position, end);
    }
    const auto text = [&](const ImVec2& at, const char* begin, const char* last) {
        drawList.AddText(ImVec2(at.x + scale, at.y + scale), ImGui::GetColorU32(palette.overlayShadow), begin, last);
        drawList.AddText(at, ImGui::GetColorU32(palette.overlayText), begin, last);
    };
    constexpr const char* kHint = "LMB orbit   MMB pan   RMB/Wheel zoom   F frame";
    text(ImVec2(position.x + margin, end.y - ImGui::GetTextLineHeight() - margin), kHint, nullptr);
    if (!frame.message.empty())
    {
        const char* const begin = frame.message.data();
        const char* const last = begin + frame.message.size();
        const ImVec2 extent = ImGui::CalcTextSize(begin, last);
        text(ImVec2(position.x + (size.x - extent.x) * 0.5f, position.y + margin), begin, last);
    }
}

void PreviewViewport::FrameAsset(const core::Aabb& bounds) noexcept
{
    FrameAsset(m_camera, bounds);
}

void PreviewViewport::FrameAsset(EditorCamera& camera, const core::Aabb& bounds) noexcept
{
    if (bounds.IsEmpty())
    {
        return;
    }
    const double radius = std::max(static_cast<double>(glm::length(bounds.GetExtents())), 0.05);
    camera.SetPose(camera.GetPosition(), kYaw, kPitch);
    camera.Focus(glm::dvec3(bounds.GetCenter()), radius * kDistanceByRadius);
}

PreviewFrame PreviewViewport::MakeFrame(const PreviewStage& stage, std::uint64_t key) const noexcept
{
    PreviewFrame result;
    result.m_extent = m_size.Get();
    result.m_image = m_image;
    result.m_world = &stage.GetWorld();
    result.m_camera = &m_camera;
    result.m_view.key = key;
    result.m_view.forcedLod = stage.GetSettings().m_forcedLod;
    result.m_view.debugView = stage.GetSettings().m_debugView;
    return result;
}

} // namespace reality::editor
