#include <RealityEditorUI/Dialogs/DialogManager.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/TextField.h>

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <deque>
#include <utility>

namespace reality::editorui
{
namespace
{

constexpr const char* kPopupId = "##RealityEditorDialog";

enum class DialogKind : std::uint8_t
{
    Message = 0,
    Confirm,
    Prompt,
    Custom,
};

struct Request
{
    DialogKind kind = DialogKind::Message;
    MessageSeverity severity = MessageSeverity::Info;
    bool isDestructive = false;
    std::string title;
    std::string message; // The label of a prompt.
    std::string confirmLabel = "OK";
    std::string value;
    std::string alternativeLabel;
    std::function<std::string(const std::string&)> validate;
    std::function<void(const std::string&)> onAccept;
    std::function<void()> onConfirm;
    std::function<void()> onCancel;
    std::function<void()> draw;
    std::function<void()> onAlternative;
};

enum class Choice : std::uint8_t
{
    None = 0,
    Confirm,
    Cancel,
    Alternative,
};

void WrappedText(const std::string& text)
{
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
}

float ButtonWidth(const char* label)
{
    return std::max(EditorTheme::Get().GetMetrics().dialogButtonWidth,
                    ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f);
}

} // namespace

// The dialogs of the previous editor of the author (C) Brayan Rivas.
struct DialogManager::Impl
{
    std::deque<std::shared_ptr<Request>> pending;
    // Shared, so that a dialog that clears the manager while it is drawn stays alive until it returns.
    std::shared_ptr<Request> current;
    bool isPopupOpen = false;
    bool isFocusWanted = false;
    bool isCloseWanted = false; // CloseCurrent.

    void Queue(Request request) { pending.push_back(std::make_shared<Request>(std::move(request))); }
    void Draw();
};

void DialogManager::Impl::Draw()
{
    if (current == nullptr)
    {
        if (pending.empty())
        {
            // Left open by Clear.
            if (isPopupOpen && ImGui::BeginPopupModal(kPopupId))
            {
                ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            isPopupOpen = false;
            return;
        }
        current = std::move(pending.front());
        pending.pop_front();
        isFocusWanted = current->kind == DialogKind::Prompt;
    }

    const EditorTheme& theme = EditorTheme::Get();
    const EditorMetrics& metrics = theme.GetMetrics();
    // Also if something else closed it.
    if (!ImGui::IsPopupOpen(kPopupId))
    {
        ImGui::OpenPopup(kPopupId);
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(metrics.dialogMinWidth, 0.0f), ImVec2(metrics.dialogMaxWidth, FLT_MAX));
    isPopupOpen = true;
    if (!ImGui::BeginPopupModal(kPopupId, nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
    {
        return;
    }

    const std::shared_ptr<Request> dialog = current;
    const bool isPrompt = dialog->kind == DialogKind::Prompt;
    // Escape belongs first to a popup of the content, and in it to the field that is being edited.
    const bool takesEscape = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)
                             && (dialog->kind != DialogKind::Custom || !ImGui::IsAnyItemActive());
    Choice choice = Choice::None;

    if (!dialog->title.empty())
    {
        if (dialog->kind != DialogKind::Custom)
        {
            const MessageSeverity severity =
                dialog->isDestructive ? MessageSeverity::Warning : dialog->severity;
            IconItem(GetSeverityIcon(severity), ImGui::GetTextLineHeight(), theme.GetSeverityColor(severity));
            ImGui::SameLine();
        }
        {
            const FontScope font(FontRole::Strong);
            ImGui::TextUnformatted(dialog->title.c_str());
        }
        ImGui::Separator();
    }

    bool isValid = true;
    if (isPrompt)
    {
        ImGui::Spacing();
        ImGui::TextUnformatted(dialog->message.c_str());
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (isFocusWanted)
        {
            ImGui::SetKeyboardFocusHere();
            isFocusWanted = false;
        }
        const EditResult edit = TextField("##Prompt", dialog->value);
        const std::string error = dialog->validate ? dialog->validate(dialog->value) : std::string();
        isValid = dialog->validate ? error.empty() : !dialog->value.empty();
        if (!error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, theme.GetPalette().error);
            WrappedText(error);
            ImGui::PopStyleColor();
        }
        if (edit.finished
            && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
        {
            if (isValid)
            {
                choice = Choice::Confirm;
            }
            else
            {
                isFocusWanted = true;
            }
        }
    }
    else if (dialog->draw)
    {
        dialog->draw();
    }
    else if (!dialog->message.empty())
    {
        WrappedText(dialog->message);
    }

    if (current != dialog) // Cleared by its content.
    {
        ImGui::EndPopup();
        return;
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const bool hasCancel = dialog->kind == DialogKind::Confirm || isPrompt;
    const char* const confirmLabel = dialog->confirmLabel.c_str();
    const float confirmWidth = ButtonWidth(confirmLabel);
    const float cancelWidth = hasCancel ? ButtonWidth("Cancel") : 0.0f;
    const char* const alternativeLabel = dialog->alternativeLabel.c_str();
    const bool hasAlternative = !dialog->alternativeLabel.empty();
    const float alternativeWidth = hasAlternative ? ButtonWidth(alternativeLabel) : 0.0f;
    const float total = confirmWidth + (hasCancel ? cancelWidth + ImGui::GetStyle().ItemSpacing.x : 0.0f)
        + (hasAlternative ? alternativeWidth + ImGui::GetStyle().ItemSpacing.x : 0.0f);
    const float room = std::max(ImGui::GetContentRegionAvail().x - total, 0.0f);
    // A dialog without a title, such as "About", centers its button.
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (dialog->title.empty() ? room * 0.5f : room));
    if (hasCancel)
    {
        if (Button("Cancel", ButtonStyle::Normal, ImVec2(cancelWidth, 0.0f)))
        {
            choice = Choice::Cancel;
        }
        ImGui::SameLine();
    }
    if (hasAlternative)
    {
        if (Button(alternativeLabel, ButtonStyle::Normal, ImVec2(alternativeWidth, 0.0f)))
        {
            choice = Choice::Alternative;
        }
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(!isValid);
    if (Button(confirmLabel, dialog->isDestructive ? ButtonStyle::Danger : ButtonStyle::Primary,
               ImVec2(confirmWidth, 0.0f)))
    {
        choice = Choice::Confirm;
    }
    ImGui::EndDisabled();
    if (choice == Choice::None && takesEscape && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        choice = Choice::Cancel;
    }

    if (std::exchange(isCloseWanted, false) && choice == Choice::None)
    {
        choice = Choice::Cancel;
    }

    if (choice == Choice::None)
    {
        ImGui::EndPopup();
        return;
    }

    // Closed before the callback runs, which may ask for another dialog or clear the manager.
    current.reset();
    ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    isPopupOpen = false;
    if (choice == Choice::Cancel)
    {
        // A custom dialog has a single way out: onClose.
        if (const std::function<void()> callback = std::move(dialog->onCancel))
        {
            callback();
        }
        else if (dialog->kind == DialogKind::Custom && dialog->onConfirm)
        {
            const std::function<void()> close = std::move(dialog->onConfirm);
            close();
        }
    }
    else if (choice == Choice::Alternative)
    {
        if (const std::function<void()> callback = std::move(dialog->onAlternative))
        {
            callback();
        }
    }
    else if (isPrompt)
    {
        if (const std::function<void(const std::string&)> callback = std::move(dialog->onAccept))
        {
            callback(dialog->value);
        }
    }
    else if (const std::function<void()> callback = std::move(dialog->onConfirm))
    {
        callback();
    }
}

DialogManager::DialogManager()
    : m_impl(std::make_unique<Impl>())
{
}

DialogManager::~DialogManager() = default;

void DialogManager::ShowMessage(std::string title, std::string message, MessageSeverity severity)
{
    Request request;
    request.severity = severity;
    request.title = std::move(title);
    request.message = std::move(message);
    m_impl->Queue(std::move(request));
}

void DialogManager::ShowConfirm(ConfirmDesc desc, std::function<void()> onConfirm, std::function<void()> onCancel,
                                std::function<void()> onAlternative)
{
    Request request;
    request.kind = DialogKind::Confirm;
    request.isDestructive = desc.isDestructive;
    request.title = std::move(desc.title);
    request.message = std::move(desc.message);
    request.confirmLabel = std::move(desc.confirmLabel);
    request.onConfirm = std::move(onConfirm);
    request.onCancel = std::move(onCancel);
    request.alternativeLabel = std::move(desc.alternativeLabel);
    request.onAlternative = std::move(onAlternative);
    m_impl->Queue(std::move(request));
}

void DialogManager::ShowPrompt(PromptDesc desc, std::function<void(const std::string& value)> onAccept,
                               std::function<void()> onCancel)
{
    Request request;
    request.kind = DialogKind::Prompt;
    request.title = std::move(desc.title);
    request.message = std::move(desc.label);
    request.value = std::move(desc.value);
    request.confirmLabel = std::move(desc.confirmLabel);
    request.validate = std::move(desc.validate);
    request.onAccept = std::move(onAccept);
    request.onCancel = std::move(onCancel);
    m_impl->Queue(std::move(request));
}

void DialogManager::ShowCustom(std::string title, std::function<void()> draw, std::function<void()> onClose)
{
    Request request;
    request.kind = DialogKind::Custom;
    request.title = std::move(title);
    request.confirmLabel = "Close";
    request.draw = std::move(draw);
    request.onConfirm = std::move(onClose);
    m_impl->Queue(std::move(request));
}

void DialogManager::Draw()
{
    m_impl->Draw();
}

void DialogManager::CloseCurrent() noexcept
{
    m_impl->isCloseWanted = m_impl->current != nullptr;
}

void DialogManager::Clear()
{
    // Moved out first: destroying what a callback captured may call back into the manager.
    const std::deque<std::shared_ptr<Request>> discarded = std::exchange(m_impl->pending, {});
    const std::shared_ptr<Request> current = std::exchange(m_impl->current, nullptr);
}

std::size_t DialogManager::GetPendingCount() const noexcept
{
    return m_impl->pending.size() + (m_impl->current != nullptr ? 1u : 0u);
}

} // namespace reality::editorui
