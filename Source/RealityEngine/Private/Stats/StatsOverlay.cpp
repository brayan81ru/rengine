#include <RealityEngine/Stats/StatsOverlay.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEngine/Stats/FrameStats.h>

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <numeric>

namespace reality::engine
{
namespace
{

core::CVar<bool> CVarVisible("sys.Stats.Visible", true, "Whether the statistics window is shown.");

constexpr float kMargin = 10.0f;
constexpr float kPlotWidth = 240.0f;
constexpr float kPlotHeight = 48.0f;

} // namespace

void StatsOverlay::Draw(const FrameStats& stats, float seconds)
{
    m_milliseconds[m_next] = std::max(seconds, 0.0f) * 1000.0f;
    m_next = (m_next + 1) % m_milliseconds.size();
    if (!CVarVisible.Get())
    {
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(kMargin, kMargin), ImGuiCond_FirstUseEver);
    bool isOpen = true;
    if (ImGui::Begin("Statistics", &isOpen,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing))
    {
        // Frames that have not happened yet do not count.
        const auto frames = std::count_if(m_milliseconds.begin(), m_milliseconds.end(),
                                          [](float value) { return value > 0.0f; });
        const float total = std::accumulate(m_milliseconds.begin(), m_milliseconds.end(), 0.0f);
        const float average = frames > 0 ? total / static_cast<float>(frames) : 0.0f;
        ImGui::Text("%.1f FPS, %.2f ms", static_cast<double>(average > 0.0f ? 1000.0f / average : 0.0f),
                    static_cast<double>(average));
        const float scale = ImGui::GetStyle().FontScaleMain;
        ImGui::PlotLines("##frameTime", m_milliseconds.data(), static_cast<int>(m_milliseconds.size()),
                         static_cast<int>(m_next), "frame time (ms)", 0.0f, FLT_MAX,
                         ImVec2(kPlotWidth * scale, kPlotHeight * scale));
        ImGui::Text("Render thread: %.2f ms", static_cast<double>(stats.renderMilliseconds));
        ImGui::Separator();
        ImGui::Text("Meshes: %u (%u culled)", stats.scene.meshes, stats.scene.culledMeshes);
        ImGui::Text("Occluded: %u (%.1f %% of those in view)", stats.scene.culling.occludedInstances,
                    static_cast<double>(stats.scene.culling.GetOccludedPercent()));
        ImGui::Text("Clusters: %u of %u (%u culled, %u occluded)", stats.scene.culling.visibleClusters,
                    stats.scene.culling.clusters, stats.scene.culling.culledClusters,
                    stats.scene.culling.occludedClusters);
        if (stats.scene.culling.droppedItems != 0)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.3f, 1.0f), "Not drawn: %u, see r.Meshlets.Max*",
                               stats.scene.culling.droppedItems);
        }
        ImGui::Text("Draws: %u, triangles: %llu", stats.scene.draws,
                    static_cast<unsigned long long>(stats.scene.triangles));
        ImGui::Text("Point and spot lights: %u, translucent draws: %u", stats.scene.punctualLights,
                    stats.scene.translucentDraws);
        ImGui::Text("Shadow maps of the Sun drawn: %u static, %u with what moves", stats.scene.staticShadowCascades,
                    stats.scene.movableShadowCascades);
        ImGui::Text("Shadows of lights: %u (%u waiting), atlas %u %%, faces drawn: %u static, %u with what moves",
                    stats.scene.shadowedLights, stats.scene.waitingShadowLights, stats.scene.usedShadowAtlasPercent,
                    stats.scene.staticShadowFaces, stats.scene.movableShadowFaces);
        if (stats.scene.rayTracingMeshes != 0)
        {
            ImGui::Text("Ray tracing: %u meshes (%.1f MiB), %u instances", stats.scene.rayTracingMeshes,
                        static_cast<double>(stats.scene.rayTracingMeshMemory) / (1024.0 * 1024.0),
                        stats.scene.rayTracingInstances);
        }
        ImGui::Text("Loaded: %u meshes, %u materials, %u textures", stats.scene.loadedMeshes,
                    stats.scene.loadedMaterials, stats.scene.loadedTextures);
        ImGui::Separator();
        if (stats.gpu.empty())
        {
            ImGui::TextDisabled("GPU times: set r.RDG.GpuTimings");
        }
        else if (ImGui::BeginTable("gpu", 2, ImGuiTableFlags_SizingFixedFit))
        {
            float sum = 0.0f;
            for (const rendercore::RdgGroupTiming& group : stats.gpu)
            {
                sum += group.milliseconds;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (group.passCount > 1)
                {
                    ImGui::Text("%s (+%u)", group.name, group.passCount - 1);
                }
                else
                {
                    ImGui::TextUnformatted(group.name);
                }
                ImGui::TableNextColumn();
                ImGui::Text("%.3f ms", static_cast<double>(group.milliseconds));
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("GPU total");
            ImGui::TableNextColumn();
            ImGui::Text("%.3f ms", static_cast<double>(sum));
            ImGui::EndTable();
        }
    }
    ImGui::End();
    if (!isOpen)
    {
        CVarVisible.Set(false);
    }
}

} // namespace reality::engine
