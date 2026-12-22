#include <RealityEditorUI/Toasts/ToastManager.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace reality::editorui
{
namespace
{

core::CVar<bool> CVarEnabled("sys.Editor.Toasts.Enabled", true, "Whether the editor shows its notices.");
core::CVar<float> CVarSeconds("sys.Editor.Toasts.Seconds", 4.0f, "How long a notice of the editor lasts, 1 to 60.");

constexpr std::size_t kMaximumToasts = 6;
constexpr float kFadeInSeconds = 0.18f;
constexpr float kFadeOutSeconds = 0.35f;

struct Toast
{
    std::uint32_t id = 0;
    MessageSeverity severity = MessageSeverity::Info;
    std::string title;
    std::string message;
    float elapsed = 0.0f;
    bool isDismissed = false;
};

float GetSeconds() noexcept
{
    const float seconds = CVarSeconds.Get();
    return seconds >= 1.0f ? std::min(seconds, 60.0f) : 1.0f;
}

} // namespace

// The notices of the previous editor of the author (C) Brayan Rivas.
struct ToastManager::Impl
{
    std::vector<Toast> toasts;
    std::uint32_t nextId = 1;

    void DrawCard(Toast& toast, float seconds);
};

void ToastManager::Impl::DrawCard(Toast& toast, float seconds)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const EditorMetrics& metrics = theme.GetMetrics();
    const ImVec4 color = theme.GetSeverityColor(toast.severity);
    const float fade =
        std::min(toast.elapsed / kFadeInSeconds, (seconds - toast.elapsed) / kFadeOutSeconds);

    ImGui::PushID(static_cast<int>(toast.id));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::clamp(fade, 0.05f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, palette.toastBg);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(color.x, color.y, color.z, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, metrics.childRounding);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, metrics.childBorderSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(metrics.toastPaddingX, metrics.toastPaddingY));

    if (ImGui::BeginChild("##Card", ImVec2(0.0f, 0.0f),
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY
                              | ImGuiChildFlags_AlwaysUseWindowPadding,
                          ImGuiWindowFlags_NoScrollbar))
    {
        const ImVec2 position = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const float line = ImGui::GetTextLineHeight();
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;

        IconItem(GetSeverityIcon(toast.severity), line, color);
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::PushTextWrapPos(right - line - ImGui::GetStyle().ItemSpacing.x);
        ImGui::TextUnformatted(toast.title.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();

        ImGui::SameLine(right - line);
        toast.isDismissed = IconButton("##Close", Icon::Close, "Close", false, line);

        if (!toast.message.empty())
        {
            ImGui::PushTextWrapPos(right);
            MutedText(toast.message.c_str());
            ImGui::PopTextWrapPos();
        }

        // The time that it has left.
        const float left = std::clamp(1.0f - toast.elapsed / seconds, 0.0f, 1.0f);
        const float height = metrics.toastProgressHeight;
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(position.x + 1.0f, position.y + size.y - height - 1.0f),
            ImVec2(position.x + 1.0f + (size.x - 2.0f) * left, position.y + size.y - 1.0f), ImGui::GetColorU32(color),
            1.0f);

        if (!ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
        {
            toast.elapsed += ImGui::GetIO().DeltaTime;
        }
    }
    else
    {
        toast.elapsed += ImGui::GetIO().DeltaTime; // Out of the screen.
    }
    ImGui::EndChild();

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    ImGui::PopID();
}

ToastManager::ToastManager()
    : m_impl(std::make_unique<Impl>())
{
}

ToastManager::~ToastManager() = default;

void ToastManager::Show(MessageSeverity severity, std::string title, std::string message)
{
    if (!CVarEnabled.Get())
    {
        return;
    }
    std::vector<Toast>& toasts = m_impl->toasts;
    if (toasts.size() >= kMaximumToasts)
    {
        toasts.erase(toasts.begin());
    }
    toasts.push_back({.id = m_impl->nextId++,
                      .severity = severity,
                      .title = std::move(title),
                      .message = std::move(message)});
}

void ToastManager::Draw(ImVec2 topLeft)
{
    if (!CVarEnabled.Get())
    {
        Clear();
        return;
    }
    const float seconds = GetSeconds();
    std::erase_if(m_impl->toasts,
                  [seconds](const Toast& toast) { return toast.isDismissed || toast.elapsed >= seconds; });
    if (m_impl->toasts.empty())
    {
        return;
    }

    const EditorMetrics& metrics = EditorTheme::Get().GetMetrics();
    ImGui::SetNextWindowPos(topLeft, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(metrics.toastWidth, 0.0f), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::Begin("##RealityEditorToasts", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove
                     | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    // Above panels and toolbars, but never above an open menu or dialog.
    if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
    {
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    }
    for (Toast& toast : m_impl->toasts)
    {
        m_impl->DrawCard(toast, seconds);
        ImGui::Dummy(ImVec2(0.0f, metrics.toastGap));
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

void ToastManager::Clear()
{
    m_impl->toasts.clear();
}

std::size_t ToastManager::GetCount() const noexcept
{
    return m_impl->toasts.size();
}

} // namespace reality::editorui
