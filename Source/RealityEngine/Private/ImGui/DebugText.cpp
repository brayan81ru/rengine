#include <RealityEngine/ImGui/DebugText.h>

#include <RealityRenderer/Scene/CameraProxy.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reality::engine
{
namespace
{

// IEC 61966-2-1: the colors of Dear ImGui are in sRGB.
float ToSrgb(float linear) noexcept
{
    const float value = std::clamp(linear, 0.0f, 1.0f);
    return value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
}

} // namespace

void DebugText::Draw(const renderer::CameraProxy& camera, const glm::dvec3& position, std::string_view text,
                     const glm::vec4& color)
{
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    if (text.empty() || display.x <= 0.0f || display.y <= 0.0f)
    {
        return;
    }
    // In double until it is relative to the camera.
    const glm::dvec3 view = glm::inverse(camera.rotation) * (position - camera.position);
    const glm::vec4 clip = camera.projection * glm::vec4(glm::vec3(view), 1.0f);
    if (!(clip.w > 0.0f))
    {
        return;
    }
    const float x = (clip.x / clip.w * 0.5f + 0.5f) * display.x;
    const float y = (0.5f - clip.y / clip.w * 0.5f) * display.y;
    if (!std::isfinite(x) || !std::isfinite(y))
    {
        return;
    }

    const ImU32 packed = ImGui::ColorConvertFloat4ToU32(ImVec4(
        ToSrgb(color.r), ToSrgb(color.g), ToSrgb(color.b), std::clamp(color.a, 0.0f, 1.0f)));
    const float lineHeight = ImGui::GetTextLineHeight();
    const auto lineCount = 1 + std::count(text.begin(), text.end(), '\n');
    float top = y - lineHeight * static_cast<float>(lineCount) * 0.5f;
    ImDrawList& list = *ImGui::GetBackgroundDrawList();
    for (std::size_t start = 0; start <= text.size();)
    {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const char* const first = text.data() + start;
        const char* const last = text.data() + end;
        const float width = ImGui::CalcTextSize(first, last).x;
        list.AddText(ImVec2(std::floor(x - width * 0.5f), std::floor(top)), packed, first, last);
        top += lineHeight;
        start = end + 1;
    }
}

} // namespace reality::engine
