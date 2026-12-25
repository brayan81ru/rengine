#include <RealityEditor/Profiler/ProfilerPanel.h>

#include "Profiler/FrameHistoryGraph.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/Section.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRenderCore/RenderThread/RenderFrame.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <span>

namespace reality::editor
{
namespace
{

core::CVar<bool> CVarEachPass("sys.Editor.Profiler.EachPass", false,
                              "Time each pass by itself instead of the groups that the render graph merges. The frame is "
                              "then a little slower than that of the game.");
core::CVar<bool> CVarSortByCost("sys.Editor.Profiler.SortByCost", true,
                                "Show the passes from the most to the least expensive, instead of in the order of the "
                                "frame.");
core::CVar<float> CVarTargetFps("sys.Editor.Profiler.TargetFps", 60.0f,
                                "Frames per second that the colors of the profiler compare the times with.",
                                core::CVarFlags::None, {.m_min = 15.0, .m_max = 480.0, .m_step = 1.0, .m_unit = "FPS"});

constexpr float kMemoryPeriod = 1.0f; // Seconds.
constexpr float kSortPeriod = 1.0f; // Seconds: rows that cost the same would change places in every frame.

// At 100 %.
constexpr float kWideWidth = 1000.0f; // From here on, the sections are side by side.
constexpr float kFrameWidth = 380.0f;
constexpr float kSceneWidth = 330.0f;
constexpr float kGraphHeight = 72.0f;
constexpr float kNumberWidth = 62.0f;
constexpr float kShareWidth = 90.0f;

constexpr double kMebibyte = 1024.0 * 1024.0;

// As the previous editor of the author (C) Brayan Rivas: a frame within its budget, or a pass under 15 % of it, is good.
ImVec4 RateFrame(float milliseconds, float budget)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    return milliseconds <= budget ? palette.success : milliseconds <= budget * 1.5f ? palette.warning : palette.error;
}

ImVec4 RatePass(float milliseconds, float budget)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    return milliseconds < budget * 0.15f ? palette.success
        : milliseconds < budget * 0.30f  ? palette.warning
                                         : palette.error;
}

void TextRight(const char* text, const ImVec4& color)
{
    const float space = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(text).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(space, 0.0f));
    ImGui::TextColored(color, "%s", text);
}

void HeaderCell(const char* label)
{
    ImGui::TableNextColumn();
    TextRight(label, editorui::EditorTheme::Get().GetPalette().textMuted);
}

void TimeCell(float milliseconds, const ImVec4& color)
{
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f", static_cast<double>(milliseconds));
    ImGui::TableNextColumn();
    TextRight(text, color);
}

// Last, average and maximum. The average has the color.
void TimeCells(const FrameHistory& history, const ImVec4& color)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    if (history.GetCount() == 0)
    {
        for (int i = 0; i < 3; ++i)
        {
            HeaderCell("-");
        }
        return;
    }
    TimeCell(history.GetLast(), palette.text);
    TimeCell(history.GetAverage(), color);
    TimeCell(history.GetMax(), palette.textMuted);
}

void SetupTimeColumns(const char* name)
{
    const float width = kNumberWidth * editorui::EditorTheme::Get().GetScale();
    ImGui::TableSetupColumn(name, ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Last", ImGuiTableColumnFlags_WidthFixed, width);
    ImGui::TableSetupColumn("Average", ImGuiTableColumnFlags_WidthFixed, width);
    ImGui::TableSetupColumn("Max", ImGuiTableColumnFlags_WidthFixed, width);
}

void TimeHeaders(const char* name)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    editorui::MutedText(name);
    HeaderCell("Last");
    HeaderCell("Average");
    HeaderCell("Max");
}

bool BeginFacts(const char* id)
{
    return ImGui::BeginTable(id, 2, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp);
}

void Fact(const char* label, const char* value, const char* help = nullptr, bool isWarning = false)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(label);
    if (help != nullptr)
    {
        ImGui::SetItemTooltip("%s", help);
    }
    ImGui::TableNextColumn();
    TextRight(value, isWarning ? palette.warning : palette.text);
}

struct Text
{
    char m_data[64] = {};
};

// With separators between the thousands.
Text Number(std::uint64_t value)
{
    Text digits;
    const int length = std::snprintf(digits.m_data, sizeof(digits.m_data), "%" PRIu64, value);
    Text text;
    std::size_t end = 0;
    for (int i = 0; i < length; ++i)
    {
        if (i != 0 && (length - i) % 3 == 0)
        {
            text.m_data[end++] = ',';
        }
        text.m_data[end++] = digits.m_data[i];
    }
    return text;
}

Text Pair(const char* word, std::uint64_t first, std::uint64_t second)
{
    const Text a = Number(first);
    const Text b = Number(second);
    Text text;
    std::snprintf(text.m_data, sizeof(text.m_data), "%.27s %.4s %.27s", a.m_data, word, b.m_data);
    return text;
}

Text Mebibytes(std::uint64_t bytes)
{
    Text text;
    std::snprintf(text.m_data, sizeof(text.m_data), "%.1f MiB", static_cast<double>(bytes) / kMebibyte);
    return text;
}

void Bar(float fraction, const ImVec4& color, float width, float height)
{
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float rounding = editorui::EditorTheme::Get().GetScale();
    drawList.AddRectFilled(min, ImVec2(min.x + width, min.y + height),
                           ImGui::GetColorU32(editorui::EditorTheme::Get().GetPalette().frameBg), rounding);
    const float filled = width * std::clamp(fraction, 0.0f, 1.0f);
    if (filled >= 1.0f)
    {
        drawList.AddRectFilled(min, ImVec2(min.x + filled, min.y + height), ImGui::GetColorU32(color), rounding);
    }
    ImGui::Dummy(ImVec2(width, height));
}

float GetBudget()
{
    return 1000.0f / std::clamp(CVarTargetFps.Get(), 1.0f, 1000.0f);
}

} // namespace

ProfilerPanel::ProfilerPanel(core::CVarRegistry& registry, const rhi::Device* device) noexcept
    : m_device(device)
    , m_timings(registry)
{
}

void ProfilerPanel::Clear()
{
    m_frame.Clear();
    m_gameThread.Clear();
    m_renderThread.Clear();
    m_passes.Clear();
    m_order.clear();
    m_sortSeconds = 0.0f;
}

void ProfilerPanel::Update(const engine::ApplicationFrame& frame, bool isVisible)
{
    m_lastFrame = isVisible ? &frame : nullptr;
    if (!isVisible)
    {
        if (m_isVisible)
        {
            m_isVisible = false;
            m_isPaused = false;
            m_timings.Set(false, false);
            Clear();
            m_memory.reset();
            m_memorySeconds = 0.0f;
        }
        return;
    }
    m_isVisible = true;
    m_memorySeconds -= frame.m_elapsedSeconds;
    if (m_memorySeconds <= 0.0f)
    {
        m_memory = m_device != nullptr ? m_device->QueryMemory() : std::nullopt;
        m_memorySeconds = kMemoryPeriod;
    }
    m_timings.Set(!m_isPaused, CVarEachPass.Get());
    if (m_isPaused)
    {
        return;
    }
    const engine::FrameStats& stats = frame.m_stats;
    if (const bool isEachPass = CVarEachPass.Get(); isEachPass != m_isEachPass)
    {
        // The rows are others. The frames that the Render Thread already had are still timed as before.
        m_isEachPass = isEachPass;
        m_passes.Clear();
        m_order.clear();
        m_lastOldGraph = stats.graphNumber + rendercore::RenderFrame::kMaxSlots;
    }
    m_frame.Add(frame.m_elapsedSeconds * 1000.0f);
    m_gameThread.Add(frame.m_gameMilliseconds);
    if (stats.graphNumber != m_graphNumber)
    {
        m_graphNumber = stats.graphNumber;
        m_renderThread.Add(stats.renderMilliseconds);
    }
    if (stats.timedGraphNumber > m_lastOldGraph)
    {
        m_passes.Add(stats.timedGraphNumber, stats.gpu);
    }
    m_sortSeconds -= frame.m_elapsedSeconds;
}

void ProfilerPanel::Draw()
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    DrawToolbar();
    if (ImGui::GetContentRegionAvail().x < kWideWidth * scale)
    {
        DrawFrame();
        DrawMemory();
        DrawPasses();
        DrawScene();
    }
    else
    {
        // The passes, which are the longest list, take what the others leave.
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float passes =
            ImGui::GetContentRegionAvail().x - (kFrameWidth + kSceneWidth) * scale - spacing * 2.0f;
        ImGui::BeginChild("##Frame", ImVec2(kFrameWidth * scale, 0.0f));
        DrawFrame();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##Passes", ImVec2(passes, 0.0f));
        DrawPasses();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##Scene", ImVec2(0.0f, 0.0f));
        DrawMemory();
        DrawScene();
        ImGui::EndChild();
    }
    m_lastFrame = nullptr; // It does not live until the next one.
}

void ProfilerPanel::DrawToolbar()
{
    using editorui::Icon;
    if (editorui::IconTextButton("##Pause", m_isPaused ? Icon::Play : Icon::Pause, m_isPaused ? "Resume" : "Pause",
                                 "Stops adding times, to look at those there are", m_isPaused))
    {
        m_isPaused = !m_isPaused;
    }
    ImGui::SameLine();
    if (editorui::IconButton("##Clear", Icon::Reset, "Forget the times that there are"))
    {
        Clear();
    }
    editorui::ToolbarSeparator();
    const bool isEachPass = CVarEachPass.Get();
    if (editorui::IconTextButton("##EachPass", Icon::Layers, "Each Pass",
                                 "Times each pass by itself, instead of the groups that the render graph merges in one "
                                 "render pass. The frame is then a little slower than that of the game.",
                                 isEachPass))
    {
        CVarEachPass.Set(!isEachPass);
    }
    ImGui::SameLine();
    const bool isSorted = CVarSortByCost.Get();
    if (editorui::IconTextButton("##Sort", Icon::List, "Sort by Cost",
                                 "From the most to the least expensive on average, instead of in the order of the frame",
                                 isSorted))
    {
        CVarSortByCost.Set(!isSorted);
        m_sortSeconds = 0.0f;
    }
    ImGui::SameLine();
    editorui::HelpMarker("These are the times of the editor: its interface and the size of its viewport are in them. "
                         "Those of the game are measured in the game.\n\nThe colors compare the averages with "
                         "sys.Editor.Profiler.TargetFps.");
}

void ProfilerPanel::DrawFrame()
{
    if (!editorui::SectionHeader("Frame", editorui::Icon::Clock))
    {
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const float budget = GetBudget();
    const float average = m_frame.GetAverage();
    ImGui::TextColored(RateFrame(average, budget), "%.2f ms  (%.0f FPS)", static_cast<double>(average),
                       average > 0.0f ? static_cast<double>(1000.0f / average) : 0.0);
    ImGui::SameLine();
    ImGui::TextDisabled("target %.0f FPS", static_cast<double>(1000.0f / budget));

    struct Series
    {
        const char* m_name = "";
        const char* m_help = "";
        FrameHistoryGraph::Line m_line{};
    };
    const std::array<Series, 4> series{{
        {"Frame", "From one frame to the next, with the wait for the screen.", {&m_frame, palette.textMuted}},
        {"Game Thread", "Without the wait for the Render Thread.", {&m_gameThread, palette.axisX}},
        {"Render Thread", "Recording and submitting, without the wait for the GPU nor for the screen.",
         {&m_renderThread, palette.axisY}},
        {"GPU", "The sum of the passes. It arrives some frames late.", {&m_passes.GetTotal(), palette.axisZ}},
    }};
    std::array<FrameHistoryGraph::Line, 4> lines{};
    for (std::size_t i = 0; i < series.size(); ++i)
    {
        lines[i] = series[i].m_line;
    }
    const float scale = editorui::EditorTheme::Get().GetScale();
    FrameHistoryGraph::Draw(lines, budget, ImVec2(ImGui::GetContentRegionAvail().x, kGraphHeight * scale));

    if (!ImGui::BeginTable("##Threads", 4, ImGuiTableFlags_BordersInnerH))
    {
        return;
    }
    SetupTimeColumns("Thread");
    TimeHeaders("Milliseconds");
    for (const Series& item : series)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        const ImVec2 position = ImGui::GetCursorScreenPos();
        const float line = ImGui::GetTextLineHeight();
        const float side = line * 0.5f;
        const ImVec2 min(position.x, position.y + (line - side) * 0.5f);
        ImGui::GetWindowDrawList()->AddRectFilled(min, ImVec2(min.x + side, min.y + side),
                                                  ImGui::GetColorU32(item.m_line.m_color), scale);
        ImGui::Dummy(ImVec2(side, line));
        ImGui::SameLine();
        ImGui::TextUnformatted(item.m_name);
        ImGui::SetItemTooltip("%s", item.m_help);
        TimeCells(*item.m_line.m_history, RateFrame(item.m_line.m_history->GetAverage(), budget));
    }
    ImGui::EndTable();
}

void ProfilerPanel::DrawMemory()
{
    if (!editorui::SectionHeader("GPU Memory", editorui::Icon::Package))
    {
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const float scale = editorui::EditorTheme::Get().GetScale();
    if (m_memory && m_memory->budget != 0)
    {
        const double fraction = static_cast<double>(m_memory->used) / static_cast<double>(m_memory->budget);
        Bar(static_cast<float>(fraction),
            fraction > 1.0       ? palette.error
                : fraction > 0.9 ? palette.warning
                                 : palette.accent,
            ImGui::GetContentRegionAvail().x, 8.0f * scale);
    }
    else
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette.textMuted);
        ImGui::TextWrapped("This device does not tell how much memory is in use (VK_EXT_memory_budget).");
        ImGui::PopStyleColor();
    }
    if (!BeginFacts("##Memory"))
    {
        return;
    }
    if (m_memory)
    {
        Fact("Used", Mebibytes(m_memory->used).m_data, "By this process, as the driver estimates it.");
        Fact("Budget", Mebibytes(m_memory->budget).m_data,
             "What the driver expects that this process can use now. It changes with what other programs do.");
    }
    if (m_device != nullptr)
    {
        Fact("Device memory", Mebibytes(m_device->GetCaps().gpu.deviceLocalMemory).m_data);
    }
    if (m_lastFrame != nullptr && m_lastFrame->m_stats.scene.rayTracingMeshes != 0)
    {
        Fact("Ray tracing meshes", Mebibytes(m_lastFrame->m_stats.scene.rayTracingMeshMemory).m_data,
             "Of the acceleration structures of the meshes.");
    }
    ImGui::EndTable();
}

void ProfilerPanel::SortPasses()
{
    const auto rows = m_passes.GetRows();
    if (m_order.size() == rows.size() && m_sortSeconds > 0.0f)
    {
        return;
    }
    m_sortSeconds = kSortPeriod;
    m_order.resize(rows.size());
    std::iota(m_order.begin(), m_order.end(), std::size_t{0});
    if (CVarSortByCost.Get())
    {
        std::ranges::sort(m_order, [rows](std::size_t a, std::size_t b) {
            const float first = rows[a].m_history.GetAverage();
            const float second = rows[b].m_history.GetAverage();
            return first != second ? first > second : a < b;
        });
    }
}

void ProfilerPanel::DrawPasses()
{
    if (!editorui::SectionHeader("GPU Passes", editorui::Icon::Layers))
    {
        return;
    }
    const FrameHistory& total = m_passes.GetTotal();
    if (total.GetCount() == 0)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, editorui::EditorTheme::Get().GetPalette().textMuted);
        ImGui::TextWrapped("Waiting for the first times. If none arrive, somebody else has set r.RDG.GpuTimings to off: "
                           "reset it in the panel CVars.");
        ImGui::PopStyleColor();
        return;
    }
    SortPasses();
    if (!ImGui::BeginTable("##Passes", 5, ImGuiTableFlags_BordersInnerH))
    {
        return;
    }
    const float budget = GetBudget();
    SetupTimeColumns("Pass");
    const float shareWidth = kShareWidth * editorui::EditorTheme::Get().GetScale();
    ImGui::TableSetupColumn("Share", ImGuiTableColumnFlags_WidthFixed, shareWidth);
    TimeHeaders("Milliseconds");
    HeaderCell("Of the total");

    const float average = total.GetAverage();
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        ImGui::TextUnformatted("Total");
    }
    TimeCells(total, RateFrame(average, budget));
    ImGui::TableNextColumn();

    const auto rows = m_passes.GetRows();
    for (const std::size_t index : m_order)
    {
        const PassTimingHistory::Row& row = rows[index];
        const float cost = row.m_history.GetAverage();
        const ImVec4 color = RatePass(cost, budget);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.m_name.c_str());
        if (row.m_passCount > 1)
        {
            ImGui::SetItemTooltip("The time of %u passes: merged, or with the same name", row.m_passCount);
            ImGui::SameLine();
            ImGui::TextDisabled("+%u", row.m_passCount - 1);
        }
        TimeCells(row.m_history, color);
        ImGui::TableNextColumn();
        const float height = ImGui::GetTextLineHeight() * 0.5f;
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + height * 0.5f);
        Bar(average > 0.0f ? cost / average : 0.0f, color, ImGui::GetContentRegionAvail().x, height);
    }
    ImGui::EndTable();
}

void ProfilerPanel::DrawScene()
{
    if (!editorui::SectionHeader("Scene", editorui::Icon::Scene) || m_lastFrame == nullptr || !BeginFacts("##Facts"))
    {
        return;
    }
    const renderer::SceneRendererStats& scene = m_lastFrame->m_stats.scene;
    const renderer::GpuCullingStats& culling = scene.culling;
    Fact("Objects", Number(scene.meshes).m_data);
    Fact("Out of view", Number(scene.culledMeshes).m_data);
    Fact("Occluded", Number(culling.occludedInstances).m_data, "Hidden behind others.");
    Fact("Triangles", Number(scene.triangles).m_data, "In each geometry pass, of an older frame.");
    Fact("Draws", Number(scene.draws).m_data, "Indirect commands in each geometry pass.");
    Fact("Translucent draws", Number(scene.translucentDraws).m_data);
    if (culling.clusters != 0)
    {
        Fact("Clusters", Pair("of", culling.visibleClusters, culling.clusters).m_data, "Drawn, of those of the objects.");
    }
    if (culling.droppedItems != 0)
    {
        Fact("Not drawn", Number(culling.droppedItems).m_data, "They do not fit: see r.Meshlets.Max*.", true);
    }
    Fact("Point and spot lights", Number(scene.punctualLights).m_data);
    Fact("Lights with shadows", Number(scene.shadowedLights).m_data);
    if (scene.waitingShadowLights != 0)
    {
        Fact("Waiting for a shadow", Number(scene.waitingShadowLights).m_data,
             "Left for another frame by the limit of faces.", true);
    }
    Fact("Shadow cascades drawn", Pair("+", scene.staticShadowCascades, scene.movableShadowCascades).m_data,
         "Of the Sun, in this frame: those of what does not move, and those of what does.");
    Fact("Shadow faces drawn", Pair("+", scene.staticShadowFaces, scene.movableShadowFaces).m_data,
         "Of the other lights, in this frame: those of what does not move, and those of what does.");
    Text atlas;
    std::snprintf(atlas.m_data, sizeof(atlas.m_data), "%u %%", scene.usedShadowAtlasPercent);
    Fact("Shadow atlas used", atlas.m_data);
    if (scene.rayTracingMeshes != 0)
    {
        Fact("Ray tracing instances", Number(scene.rayTracingInstances).m_data);
    }
    Fact("Loaded meshes", Number(scene.loadedMeshes).m_data);
    Fact("Loaded materials", Number(scene.loadedMaterials).m_data);
    Fact("Loaded textures", Number(scene.loadedTextures).m_data);
    ImGui::EndTable();
}

} // namespace reality::editor
