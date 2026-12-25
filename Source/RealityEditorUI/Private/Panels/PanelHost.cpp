#include <RealityEditorUI/Panels/PanelHost.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Panels/PanelHostMetrics.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/ScaleMetrics.h>

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <sstream>
#include <utility>
#include <vector>

namespace reality::editorui
{
namespace
{

constexpr std::string_view kHeader = "RealityLayout 2";
constexpr std::string_view kPanelKey = "panel ";
constexpr std::string_view kIniMarker = "ini";

bool IsValidId(std::string_view id)
{
    return !id.empty() && std::ranges::all_of(id, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_';
    });
}

// The part after "###" is the id of the window: the title may change.
std::string WindowName(const PanelDesc& panel)
{
    // Dock tabs have no place for an icon, so the glyph is painted over these spaces (as the previous editor did).
    return (panel.icon == Icon::None ? "" : "      ") + panel.title + "###" + panel.id;
}

void DrawTabIcon(Icon icon)
{
    const ImGuiWindow* window = ImGui::GetCurrentWindowRead();
    if (icon == Icon::None || !window->DockIsActive || window->DockNode == nullptr
        || window->DockNode->HostWindow == nullptr)
    {
        return;
    }
    const ImRect tab = window->DC.DockTabItemRect;
    const float size = ImGui::GetFontSize() * 0.9f;
    if (tab.GetWidth() < size * 2.0f)
    {
        return;
    }
    ImDrawList& drawList = *window->DockNode->HostWindow->DrawList;
    drawList.PushClipRect(tab.Min, tab.Max);
    DrawIcon(drawList, icon,
             ImVec2(tab.Min.x + ImGui::GetStyle().FramePadding.x, tab.Min.y + (tab.GetHeight() - size) * 0.5f), size,
             ImGui::GetColorU32(EditorTheme::Get().GetPalette().iconTint));
    drawList.PopClipRect();
}

} // namespace

struct PanelHost::Impl
{
    struct State
    {
        bool isVisible = true;
        bool isPlaced = true; // false: added after the loaded layout was saved.
        std::string windowName; // Made once, so that Draw allocates nothing.
    };

    std::vector<PanelDesc> panels; // By region and order.
    std::vector<State> states; // As panels.
    ImGuiID dockspace = ImHashStr("RealityDockSpace");
    ImVec2 centralPosition;
    ImVec2 centralSize{1.0f, 1.0f};
    std::string_view focused;
    std::string focusRequest;
    bool isBuildPending = true;
    bool isDrawing = false;
    bool isResizing = false;
    bool isChanged = false;

    std::size_t Find(std::string_view id) const
    {
        for (std::size_t i = 0; i < panels.size(); ++i)
        {
            if (panels[i].id == id)
            {
                return i;
            }
        }
        return panels.size();
    }

    void BuildDefault(const ImVec2& size);
    void PlaceNewPanels();
};

void PanelHost::Impl::BuildDefault(const ImVec2& size)
{
    const PanelHostMetrics metrics = [] {
        return ScaleMetrics(PanelHostMetrics{}, EditorTheme::Get().GetScale());
    }();
    const auto has = [this](PanelRegion region) {
        return std::ranges::any_of(panels, [region](const PanelDesc& panel) { return panel.region == region; });
    };

    ImGui::DockBuilderRemoveNode(dockspace);
    ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace, size);

    std::array<ImGuiID, kPanelRegionCount> nodes{};
    ImGuiID center = dockspace;
    // The right column first, so that it has the whole height; the bottom one only under the center.
    if (has(PanelRegion::RightTop) || has(PanelRegion::RightBottom))
    {
        ImGuiID right = 0;
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, std::min(metrics.rightWidth / size.x, kMaxRightRatio),
                                    &right, &center);
        ImGuiID top = right;
        ImGuiID bottom = right;
        if (has(PanelRegion::RightTop) && has(PanelRegion::RightBottom))
        {
            ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, kRightBottomRatio, &bottom, &top);
        }
        nodes[static_cast<std::size_t>(PanelRegion::RightTop)] = top;
        nodes[static_cast<std::size_t>(PanelRegion::RightBottom)] = bottom;
    }
    if (has(PanelRegion::Left))
    {
        const float width = ImGui::DockBuilderGetNode(center)->Size.x;
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Left,
                                    std::min(metrics.leftWidth / std::max(width, 1.0f), kMaxLeftRatio),
                                    &nodes[static_cast<std::size_t>(PanelRegion::Left)], &center);
    }
    if (has(PanelRegion::Bottom))
    {
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, std::min(metrics.bottomHeight / size.y, kMaxBottomRatio),
                                    &nodes[static_cast<std::size_t>(PanelRegion::Bottom)], &center);
    }
    std::array<bool, kPanelRegionCount> hasFront{};
    for (std::size_t i = 0; i < panels.size(); ++i)
    {
        const std::size_t region = static_cast<std::size_t>(panels[i].region);
        const std::string name = WindowName(panels[i]);
        ImGui::DockBuilderDockWindow(name.c_str(), nodes[region]);
        states[i].isPlaced = true;
        if (!hasFront[region] && states[i].isVisible)
        {
            hasFront[region] = true;
            if (ImGuiDockNode* node = ImGui::DockBuilderGetNode(nodes[region]))
            {
                node->SelectedTabId = ImHashStr("#TAB", 0, ImHashStr(name.c_str()));
            }
        }
    }
    ImGui::DockBuilderFinish(dockspace);
}

void PanelHost::Impl::PlaceNewPanels()
{
    for (std::size_t i = 0; i < panels.size(); ++i)
    {
        if (states[i].isPlaced)
        {
            continue;
        }
        ImGuiID target = 0;
        for (std::size_t j = 0; j < panels.size() && target == 0; ++j)
        {
            if (states[j].isPlaced && panels[j].region == panels[i].region)
            {
                const std::string other = WindowName(panels[j]);
                if (const ImGuiWindowSettings* settings = ImGui::FindWindowSettingsByID(ImHashStr(other.c_str())))
                {
                    target = settings->DockId;
                }
            }
        }
        const ImGuiDockNode* central = ImGui::DockBuilderGetCentralNode(dockspace);
        if (target == 0 && central != nullptr)
        {
            const PanelRegion region = panels[i].region;
            const ImGuiDir direction = region == PanelRegion::Bottom ? ImGuiDir_Down
                : region == PanelRegion::Left                        ? ImGuiDir_Left
                                                                     : ImGuiDir_Right;
            ImGui::DockBuilderSplitNode(central->ID, direction, 0.25f, &target, nullptr);
        }
        const std::string name = WindowName(panels[i]);
        ImGui::DockBuilderDockWindow(name.c_str(), target);
        states[i].isPlaced = true;
        isChanged = true;
    }
}

PanelHost::PanelHost()
    : m_impl(std::make_unique<Impl>())
{
}

PanelHost::~PanelHost() = default;

void PanelHost::AddPanel(PanelDesc panel)
{
    Impl& impl = *m_impl;
    REALITY_ASSERT(!impl.isDrawing);
    REALITY_ASSERT_MSG(IsValidId(panel.id) && impl.Find(panel.id) == impl.panels.size(), "Invalid or repeated panel id");
    const auto position = std::ranges::find_if(impl.panels, [&panel](const PanelDesc& other) {
        return std::pair(other.region, other.order) > std::pair(panel.region, panel.order);
    });
    const auto index = position - impl.panels.begin();
    impl.states.insert(impl.states.begin() + index,
                       {.isVisible = panel.isVisible, .isPlaced = false, .windowName = WindowName(panel)});
    impl.panels.insert(position, std::move(panel));
}

std::span<const PanelDesc> PanelHost::GetPanels() const noexcept
{
    return m_impl->panels;
}

bool PanelHost::IsVisible(std::string_view id) const
{
    const std::size_t index = m_impl->Find(id);
    return index < m_impl->panels.size() && m_impl->states[index].isVisible;
}

void PanelHost::SetVisible(std::string_view id, bool isVisible)
{
    const std::size_t index = m_impl->Find(id);
    if (index < m_impl->panels.size() && m_impl->states[index].isVisible != isVisible)
    {
        m_impl->states[index].isVisible = isVisible;
        m_impl->isChanged = true;
    }
}

void PanelHost::Focus(std::string_view id)
{
    if (m_impl->Find(id) < m_impl->panels.size())
    {
        SetVisible(id, true);
        m_impl->focusRequest = id;
    }
}

void PanelHost::ResetLayout()
{
    for (std::size_t i = 0; i < m_impl->panels.size(); ++i)
    {
        m_impl->states[i].isVisible = m_impl->panels[i].isVisible;
    }
    m_impl->isBuildPending = true;
    m_impl->isChanged = true;
}

void PanelHost::Draw(const ImVec2& position, const ImVec2& size)
{
    Impl& impl = *m_impl;
    const ImVec2 area(std::max(size.x, 1.0f), std::max(size.y, 1.0f));

    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(area);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoBringToFrontOnFocus
        | ImGuiWindowFlags_NoNav;
    ImGui::Begin("###RealityDockHost", nullptr, kFlags);
    ImGui::PopStyleVar(2);
    if (impl.isBuildPending)
    {
        impl.BuildDefault(area);
        impl.isBuildPending = false;
    }
    // The gutter between the panels, and the separators as thick as the splitters of the widgets.
    const EditorTheme& theme = EditorTheme::Get();
    ImGui::PushStyleColor(ImGuiCol_Separator, theme.GetPalette().windowBg);
    ImGui::PushStyleVar(ImGuiStyleVar_DockingSeparatorSize, theme.GetMetrics().splitterLineThickness);
    ImGui::DockSpace(impl.dockspace, area,
                     ImGuiDockNodeFlags_NoDockingOverCentralNode | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    impl.PlaceNewPanels();
    ImGui::End();

    ImVec2 centralSize = area;
    impl.centralPosition = position;
    if (const ImGuiDockNode* central = ImGui::DockBuilderGetCentralNode(impl.dockspace))
    {
        impl.centralPosition = central->Pos;
        centralSize = ImVec2(std::max(central->Size.x, 1.0f), std::max(central->Size.y, 1.0f));
    }
    const bool hasResized = centralSize.x != impl.centralSize.x || centralSize.y != impl.centralSize.y;
    impl.isResizing = ImGui::IsMouseDown(ImGuiMouseButton_Left) && (hasResized || impl.isResizing);
    impl.centralSize = centralSize;

    impl.isDrawing = true;
    impl.focused = {};
    for (std::size_t i = 0; i < impl.panels.size(); ++i)
    {
        if (!impl.states[i].isVisible)
        {
            continue;
        }
        const PanelDesc& panel = impl.panels[i];
        const std::string& name = impl.states[i].windowName;
        // A window that was not drawn yet has no tab to bring to the front: the request waits for the next frame.
        if (impl.focusRequest == panel.id)
        {
            const ImGuiWindow* const window = ImGui::FindWindowByName(name.c_str());
            if (window != nullptr && window->WasActive)
            {
                ImGui::SetNextWindowFocus();
                impl.focusRequest.clear();
            }
        }
        bool isOpen = true;
        // Only the tabs close: a region does not have a second button that closes all of them.
        ImGuiWindowClass windowClass;
        windowClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton | ImGuiDockNodeFlags_NoWindowMenuButton;
        ImGui::SetNextWindowClass(&windowClass);
        const bool isExpanded = ImGui::Begin(name.c_str(), &isOpen, ImGuiWindowFlags_NoCollapse);
        DrawTabIcon(panel.icon);
        if (isExpanded && panel.draw)
        {
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
            {
                impl.focused = panel.id;
            }
            panel.draw();
        }
        ImGui::End();
        if (!isOpen)
        {
            SetVisible(panel.id, false);
        }
    }
    impl.isDrawing = false;

    // Dear ImGui asks for it a moment after each change, because it has no file.
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantSaveIniSettings)
    {
        io.WantSaveIniSettings = false;
        impl.isChanged = true;
    }
}

ImVec2 PanelHost::GetCentralPosition() const noexcept
{
    return m_impl->centralPosition;
}

ImVec2 PanelHost::GetCentralSize() const noexcept
{
    return m_impl->centralSize;
}

bool PanelHost::IsResizing() const noexcept
{
    return m_impl->isResizing;
}

std::string_view PanelHost::GetFocusedPanel() const noexcept
{
    return m_impl->focused;
}

std::string PanelHost::SaveLayout() const
{
    REALITY_ASSERT(!m_impl->isDrawing);
    std::string text(kHeader);
    text += '\n';
    for (std::size_t i = 0; i < m_impl->panels.size(); ++i)
    {
        text += kPanelKey;
        text += m_impl->panels[i].id;
        text += m_impl->states[i].isVisible ? " 1\n" : " 0\n";
    }
    text += kIniMarker;
    text += '\n';
    std::size_t length = 0;
    const char* ini = ImGui::SaveIniSettingsToMemory(&length);
    text.append(ini, length);
    return text;
}

bool PanelHost::LoadLayout(std::string_view layout)
{
    std::istringstream stream{std::string(layout)};
    std::string line;
    const auto read = [&stream, &line] {
        if (!std::getline(stream, line))
        {
            return false;
        }
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        return true;
    };
    if (!read() || line != kHeader)
    {
        return false;
    }
    std::vector<std::pair<std::string, bool>> known;
    bool hasIni = false;
    while (read())
    {
        if (line == kIniMarker)
        {
            hasIni = true;
            break;
        }
        const std::size_t space = line.rfind(' ');
        if (!line.starts_with(kPanelKey) || space < kPanelKey.size() || space + 2 != line.size())
        {
            return false;
        }
        known.emplace_back(line.substr(kPanelKey.size(), space - kPanelKey.size()), line.back() == '1');
    }
    if (!hasIni)
    {
        return false;
    }
    const std::string ini{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    ImGui::LoadIniSettingsFromMemory(ini.data(), ini.size());

    for (std::size_t i = 0; i < m_impl->panels.size(); ++i)
    {
        const auto found = std::ranges::find(known, m_impl->panels[i].id, &std::pair<std::string, bool>::first);
        const bool isKnown = found != known.end();
        m_impl->states[i].isVisible = isKnown ? found->second : m_impl->panels[i].isVisible;
        m_impl->states[i].isPlaced = isKnown;
    }
    m_impl->isBuildPending = false;
    return true;
}

bool PanelHost::ConsumeLayoutChanged()
{
    return std::exchange(m_impl->isChanged, false);
}

} // namespace reality::editorui
