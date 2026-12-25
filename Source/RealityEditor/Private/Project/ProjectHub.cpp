// The layout of the Project Hub of the previous editor (ProjectHub.cpp and ProjectHubDraw.cpp), of the same author.
#include <RealityEditor/Project/ProjectHub.h>

#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformFileDialog.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityCore/Project/ProjectLayout.h>
#include <RealityEditor/Project/ProjectCreator.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/ContextMenu.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/TextField.h>

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;
using editorui::ButtonStyle;
using editorui::Icon;

std::string Utf8(const fs::path& path)
{
    return core::Paths::ToUtf8(path).value_or("?");
}

const editorui::EditorPalette& Palette()
{
    return editorui::EditorTheme::Get().GetPalette();
}

float Scale()
{
    return editorui::EditorTheme::Get().GetScale();
}

bool Exists(const RecentProject& project)
{
    std::error_code error;
    return fs::is_regular_file(project.m_root / std::string(core::ProjectFile::kFileName), error);
}

std::string Name(const RecentProject& project)
{
    return project.m_name.empty() ? Utf8(project.m_root.filename()) : project.m_name;
}

// In UTC: the zones of time are not the same in every standard library.
std::string FormatDate(std::int64_t seconds)
{
    if (seconds <= 0)
    {
        return "Never";
    }
    const std::chrono::sys_seconds time{std::chrono::seconds(seconds)};
    const auto day = std::chrono::floor<std::chrono::days>(time);
    const std::chrono::year_month_day date{day};
    const std::chrono::hh_mm_ss clock{time - day};
    char text[64];
    std::snprintf(text, sizeof(text), "%04d-%02u-%02u %02d:%02d UTC", static_cast<int>(date.year()),
                  static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()),
                  static_cast<int>(clock.hours().count()), static_cast<int>(clock.minutes().count()));
    return text;
}

// Cut with "..." to fit, at the end of a whole character of UTF-8.
std::string Ellipsize(std::string text, float width)
{
    if (ImGui::CalcTextSize(text.c_str()).x <= width)
    {
        return text;
    }
    while (!text.empty() && ImGui::CalcTextSize((text + "...").c_str()).x > width)
    {
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80)
        {
            text.pop_back();
        }
        if (!text.empty())
        {
            text.pop_back();
        }
    }
    return text + "...";
}

void Heading(const char* text)
{
    ImGui::Dummy(ImVec2(0.0f, 40.0f * Scale()));
    const editorui::FontScope font(editorui::FontRole::Title);
    ImGui::TextUnformatted(text);
}

// The gradient behind the Hub, and its soft circle of the color of the theme. The circle has its color already mixed
// in each corner: the interface blends in linear space, where an alpha this low over a dark color looks much stronger.
void DrawBackdrop(ImDrawList& drawList, ImVec2 origin, ImVec2 size, float sidebar)
{
    // Top left, top right, bottom right and bottom left.
    static constexpr ImVec4 kCorners[] = {{0.075f, 0.09f, 0.11f, 1.0f},
                                   {0.055f, 0.065f, 0.08f, 1.0f},
                                   {0.035f, 0.04f, 0.05f, 1.0f},
                                   {0.05f, 0.06f, 0.075f, 1.0f}};
    constexpr float kGlow = 0.055f;
    constexpr int kSegments = 64;
    drawList.AddRectFilledMultiColor(
        origin, ImVec2(origin.x + size.x, origin.y + size.y), ImGui::GetColorU32(kCorners[0]),
        ImGui::GetColorU32(kCorners[1]), ImGui::GetColorU32(kCorners[2]), ImGui::GetColorU32(kCorners[3]));

    const ImVec4 accent = Palette().accent;
    const auto getColor = [&](ImVec2 point) {
        const float u = std::clamp((point.x - origin.x) / size.x, 0.0f, 1.0f);
        const float v = std::clamp((point.y - origin.y) / size.y, 0.0f, 1.0f);
        const auto mix = [&](float ImVec4::*channel) {
            const float top = std::lerp(kCorners[0].*channel, kCorners[1].*channel, u);
            const float bottom = std::lerp(kCorners[3].*channel, kCorners[2].*channel, u);
            return std::lerp(std::lerp(top, bottom, v), accent.*channel, kGlow);
        };
        return ImGui::GetColorU32(ImVec4(mix(&ImVec4::x), mix(&ImVec4::y), mix(&ImVec4::z), 1.0f));
    };
    const ImVec2 center(origin.x + sidebar * 0.7f, origin.y + size.y * 0.12f);
    const float radius = size.y * 0.48f;
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
    drawList.PrimReserve(kSegments * 3, kSegments + 1);
    const unsigned int first = drawList._VtxCurrentIdx;
    drawList.PrimWriteVtx(center, white, getColor(center));
    for (int i = 0; i < kSegments; ++i)
    {
        const float angle = static_cast<float>(i) * 2.0f * std::numbers::pi_v<float> / kSegments;
        const ImVec2 point(center.x + radius * std::cos(angle), center.y + radius * std::sin(angle));
        drawList.PrimWriteVtx(point, white, getColor(point));
        drawList.PrimWriteIdx(static_cast<ImDrawIdx>(first));
        drawList.PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + i));
        drawList.PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + (i + 1) % kSegments));
    }
}

void ErrorText(const std::string& error)
{
    if (!error.empty())
    {
        ImGui::Dummy(ImVec2(0.0f, 14.0f * Scale()));
        ImGui::TextColored(Palette().error, "%s", error.c_str());
    }
}

} // namespace

struct ProjectHub::Impl
{
    enum class Page
    {
        Details,
        Create,
        OpenPath,
    };

    enum class SystemDialog
    {
        None,
        Project,
        Parent,
    };

    ProjectHubDesc m_desc{};
    editorui::DialogManager* m_dialogs = nullptr;
    Page m_page = Page::Details;
    SystemDialog m_systemDialog = SystemDialog::None;
    RecentProject m_selected{};
    std::string m_startScene{};
    std::string m_search{};
    std::string m_name = "MyGame";
    std::string m_parent{};
    std::size_t m_template = 0;
    std::string m_path{};
    std::string m_error{};
    std::optional<RecentProject> m_result{};
    bool m_isQuitRequested = false;

    void Select(const RecentProject& project)
    {
        m_selected = project;
        m_page = Page::Details;
        m_error.clear();
        m_startScene.clear();
        const core::ProjectLayout layout(project.m_root);
        if (const auto text = core::FileSystem::ReadText(layout.GetConfigFile()))
        {
            m_startScene =
                core::IniDocument::Parse(*text).Find("CVars", "sys.Project.StartupScene").value_or(std::string());
        }
    }

    // path: a project folder or its Project.rproject. false, with m_error, if it is not a project.
    bool Open(const fs::path& path, const fs::path& library)
    {
        std::string reason;
        const auto layout = core::ProjectLayout::Find(path, library, reason);
        const auto text = layout ? core::FileSystem::ReadText(layout->GetProjectFile()) : std::nullopt;
        const auto descriptor = text ? core::ProjectFile::Read(*text, reason) : std::nullopt;
        if (!descriptor)
        {
            m_error = reason.empty() ? std::string("The project cannot be read.") : reason;
            return false;
        }
        RecentProject project;
        project.m_root = layout->GetRoot();
        project.m_library = library;
        project.m_name = descriptor->m_name;
        m_result = std::move(project);
        return true;
    }

    ProjectCreateDesc GetCreateDesc() const
    {
        ProjectCreateDesc desc;
        desc.m_name = m_name;
        desc.m_parent = core::Paths::FromUtf8(m_parent).value_or(fs::path());
        if (m_template < m_desc.m_templates.size())
        {
            desc.m_template = m_desc.m_templates[m_template].m_directory;
        }
        desc.m_engineVersion = m_desc.m_engineVersion;
        return desc;
    }

    void DrawRow(const RecentProject& project, float width, bool isSample)
    {
        const float scale = Scale();
        const bool isMissing = !Exists(project);
        const bool isSelected = project.m_root == m_selected.m_root;
        const float height = 58.0f * scale;
        const std::string id = Utf8(project.m_root);
        ImGui::PushID(id.c_str());
        const ImVec2 start = ImGui::GetCursorScreenPos();
        // Quieter than a selection: the text of the row must stay readable, and the bar at its left marks it.
        ImGui::PushStyleColor(ImGuiCol_Header, Palette().header);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Palette().headerHovered);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, Palette().headerActive);
        const bool isClicked = ImGui::Selectable("##RecentProject", isSelected,
                                                 ImGuiSelectableFlags_AllowDoubleClick, ImVec2(width, height));
        ImGui::PopStyleColor(3);
        if (isClicked)
        {
            Select(project);
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !isMissing)
            {
                static_cast<void>(Open(project.m_root, project.m_library));
            }
        }
        bool isRemoved = false;
        if (const editorui::ContextMenu menu("##RecentProjectMenu"); menu.IsOpen())
        {
            if (editorui::MenuItem("Open", Icon::Folder, nullptr, !isMissing))
            {
                Select(project);
                static_cast<void>(Open(project.m_root, project.m_library));
            }
            if (!isSample)
            {
                if (editorui::MenuItem("Locate...", Icon::Search))
                {
                    m_page = Page::OpenPath;
                }
                ImGui::Separator();
                isRemoved = editorui::MenuItem("Remove from Recent", Icon::Trash);
            }
        }
        const ImVec2 end(start.x + width, start.y + height);
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        if (isSelected)
        {
            drawList.AddRectFilled(ImVec2(start.x, start.y + 2.0f), ImVec2(start.x + 3.0f, end.y - 2.0f),
                                   ImGui::GetColorU32(Palette().accent), 2.0f);
        }
        editorui::DrawIcon(drawList, Icon::Scene, ImVec2(start.x + 14.0f * scale, start.y + 12.0f * scale),
                           19.0f * scale, ImGui::GetColorU32(isMissing ? Palette().textMuted : Palette().accent));
        const float textX = start.x + 42.0f * scale;
        const std::string name = Ellipsize(Name(project), width - 120.0f * scale);
        drawList.AddText(ImVec2(textX, start.y + 8.0f * scale),
                         ImGui::GetColorU32(isMissing ? Palette().textMuted : Palette().text), name.c_str());
        const std::string shown = Ellipsize(id, width - 52.0f * scale);
        drawList.AddText(ImVec2(textX, start.y + 29.0f * scale), ImGui::GetColorU32(Palette().textMuted),
                         shown.c_str());
        if (isMissing)
        {
            const char* const badge = "Missing";
            const float badgeWidth = ImGui::CalcTextSize(badge).x + 12.0f * scale;
            const ImVec2 corner(end.x - badgeWidth - 10.0f * scale, start.y + 8.0f * scale);
            ImVec4 color = Palette().error;
            color.w = 0.18f;
            drawList.AddRectFilled(corner, ImVec2(corner.x + badgeWidth, corner.y + 18.0f * scale),
                                   ImGui::GetColorU32(color), 3.0f);
            drawList.AddText(ImVec2(corner.x + 6.0f * scale, corner.y + 1.0f * scale),
                             ImGui::GetColorU32(Palette().error), badge);
        }
        ImGui::PopID();
        if (isRemoved)
        {
            const fs::path removed = project.m_root; // project is inside of the list.
            m_desc.m_recent.Remove(removed);
            if (m_selected.m_root == removed)
            {
                m_selected = {};
            }
        }
    }

    void DrawList(const char* title, std::span<const RecentProject> projects, float width, bool isSample)
    {
        ImGui::TextDisabled("%s  %zu", title, projects.size());
        bool isAny = false;
        for (std::size_t i = 0; i < projects.size(); ++i)
        {
            const RecentProject& project = projects[i];
            if (editorui::MatchesSearch(Name(project) + " " + Utf8(project.m_root), m_search))
            {
                const std::size_t count = isSample ? projects.size() : m_desc.m_recent.GetProjects().size();
                DrawRow(project, width, isSample);
                isAny = true;
                if (!isSample && count != m_desc.m_recent.GetProjects().size())
                {
                    break; // One was removed: the rest, in the next frame.
                }
            }
        }
        if (!isAny)
        {
            editorui::MutedText(m_search.empty() ? "No recent projects." : "No matching projects.");
        }
    }

    void DrawSidebar(float width)
    {
        const float scale = Scale();
        ImGui::PushStyleColor(ImGuiCol_ChildBg, Palette().panelBg);
        ImGui::BeginChild("##HubSidebar", ImVec2(width, 0.0f));
        ImGui::Dummy(ImVec2(0.0f, 20.0f * scale));
        ImGui::SetCursorPosX(22.0f * scale);
        if (m_desc.m_logo != 0)
        {
            const float height = 44.0f * scale;
            ImGui::Image(m_desc.m_logo, ImVec2(height * m_desc.m_logoAspect, height));
        }
        else
        {
            const editorui::FontScope font(editorui::FontRole::Title);
            ImGui::TextUnformatted("REALITY");
        }
        ImGui::SetCursorPosX(22.0f * scale);
        ImGui::TextDisabled("STUDIO  /  PROJECT HUB");
        ImGui::Dummy(ImVec2(0.0f, 18.0f * scale));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, 10.0f * scale));

        const float buttonWidth = width - 40.0f * scale;
        ImGui::SetCursorPosX(20.0f * scale);
        if (editorui::Button("New Project", ButtonStyle::Primary, ImVec2(buttonWidth, 0.0f)))
        {
            m_page = Page::Create;
            m_error.clear();
        }
        ImGui::SetCursorPosX(20.0f * scale);
        if (editorui::Button("Open Project", ButtonStyle::Normal, ImVec2(buttonWidth, 0.0f)))
        {
            m_systemDialog = SystemDialog::Project;
        }
        ImGui::Dummy(ImVec2(0.0f, 8.0f * scale));
        ImGui::SetCursorPosX(20.0f * scale);
        ImGui::SetNextItemWidth(buttonWidth);
        editorui::SearchField("##HubSearch", m_search, "Search projects...");
        ImGui::Dummy(ImVec2(0.0f, 10.0f * scale));

        const float footer = 48.0f * scale;
        const float rowWidth = width - 32.0f * scale;
        ImGui::SetCursorPosX(12.0f * scale);
        ImGui::BeginChild("##RecentProjects", ImVec2(width - 16.0f * scale, -footer));
        DrawList("RECENT PROJECTS", m_desc.m_recent.GetProjects(), rowWidth, false);
        if (!m_desc.m_samples.empty())
        {
            ImGui::Dummy(ImVec2(0.0f, 10.0f * scale));
            DrawList("SAMPLES", m_desc.m_samples, rowWidth, true);
        }
        ImGui::EndChild();

        const float footerY = ImGui::GetWindowHeight() - 40.0f * scale;
        ImGui::SetCursorPos(ImVec2(22.0f * scale, footerY));
        ImGui::TextDisabled("Reality Engine %s", m_desc.m_engineVersion.c_str());
        ImGui::SetCursorPos(ImVec2(22.0f * scale, footerY + 18.0f * scale));
        ImGui::TextDisabled("Vulkan  |  Windows / Linux / macOS");
        ImGui::SetCursorPos(ImVec2(width - 62.0f * scale, footerY + 16.0f * scale));
        if (ImGui::SmallButton("Quit"))
        {
            m_isQuitRequested = true;
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    void DrawWelcome()
    {
        const float scale = Scale();
        Heading("Build something real.");
        ImGui::Spacing();
        ImGui::TextWrapped("Open a recent project, create a new world, or browse to an existing project folder.");
        ImGui::Dummy(ImVec2(0.0f, 24.0f * scale));
        if (editorui::Button("Create New Project", ButtonStyle::Primary, ImVec2(220.0f * scale, 0.0f)))
        {
            m_page = Page::Create;
        }
        ImGui::SameLine();
        if (editorui::Button("Browse Projects...", ButtonStyle::Normal, ImVec2(200.0f * scale, 0.0f)))
        {
            m_systemDialog = SystemDialog::Project;
        }
        ImGui::Dummy(ImVec2(0.0f, 34.0f * scale));
        editorui::IconItem(Icon::Layers, 18.0f * scale, Palette().accent);
        ImGui::SameLine();
        ImGui::TextDisabled("Recent projects appear here and in the launcher list.");
        ErrorText(m_error);
    }

    void DrawDetails()
    {
        const float scale = Scale();
        const bool isMissing = !Exists(m_selected);
        Heading(Name(m_selected).c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", Utf8(m_selected.m_root).c_str());
        ImGui::Dummy(ImVec2(0.0f, 20.0f * scale));
        editorui::Badge(isMissing ? "Project file missing" : "Ready to open",
                        isMissing ? Palette().error : Palette().success);
        ImGui::Dummy(ImVec2(0.0f, 18.0f * scale));
        ImGui::TextDisabled("Start scene");
        ImGui::SameLine(150.0f * scale);
        ImGui::TextUnformatted(m_startScene.empty() ? "-" : m_startScene.c_str());
        ImGui::TextDisabled("Project root");
        ImGui::SameLine(150.0f * scale);
        ImGui::TextWrapped("%s", Utf8(m_selected.m_root).c_str());
        ImGui::TextDisabled("Last opened");
        ImGui::SameLine(150.0f * scale);
        ImGui::TextUnformatted(FormatDate(m_selected.m_openedAt).c_str());
        ImGui::Dummy(ImVec2(0.0f, 26.0f * scale));
        ImGui::BeginDisabled(isMissing);
        if (editorui::Button("Open Project##Selected", ButtonStyle::Primary, ImVec2(180.0f * scale, 0.0f)))
        {
            static_cast<void>(Open(m_selected.m_root, m_selected.m_library));
        }
        ImGui::EndDisabled();
        if (isMissing)
        {
            ImGui::SameLine();
            if (editorui::Button("Locate...", ButtonStyle::Normal, ImVec2(140.0f * scale, 0.0f)))
            {
                m_page = Page::OpenPath;
            }
        }
        ErrorText(m_error);
    }

    void DrawCreate()
    {
        const float scale = Scale();
        Heading("Create a new project");
        ImGui::Spacing();
        ImGui::TextWrapped("The project is a copy of a template: its assets, its settings and a ready-to-edit starter "
                           "scene.");
        ImGui::Dummy(ImVec2(0.0f, 18.0f * scale));
        ImGui::TextDisabled("Template");
        for (std::size_t i = 0; i < m_desc.m_templates.size(); ++i)
        {
            const ProjectTemplate& entry = m_desc.m_templates[i];
            if (ImGui::RadioButton(entry.m_name.c_str(), m_template == i))
            {
                m_template = i;
            }
            ImGui::SameLine(150.0f * scale);
            ImGui::TextDisabled("%s", entry.m_description.c_str());
        }
        ImGui::Dummy(ImVec2(0.0f, 8.0f * scale));
        ImGui::TextDisabled("Project name");
        ImGui::SetNextItemWidth(420.0f * scale);
        editorui::TextField("##NewProjectName", m_name, "MyGame");
        ImGui::Dummy(ImVec2(0.0f, 8.0f * scale));
        ImGui::TextDisabled("Parent folder");
        ImGui::SetNextItemWidth(420.0f * scale);
        editorui::TextField("##NewProjectParent", m_parent, "folder");
        ImGui::SameLine();
        if (editorui::Button("Browse...##Parent", ButtonStyle::Normal, ImVec2(110.0f * scale, 0.0f)))
        {
            m_systemDialog = SystemDialog::Parent;
        }
        const ProjectCreateDesc desc = GetCreateDesc();
        ImGui::Dummy(ImVec2(0.0f, 8.0f * scale));
        ImGui::TextDisabled("Will create");
        ImGui::SameLine();
        ImGui::TextWrapped("%s", (m_parent + "/" + m_name).c_str());
        const std::string invalid = ProjectCreator::Validate(desc);
        ErrorText(invalid.empty() ? m_error : invalid);
        ImGui::Dummy(ImVec2(0.0f, 20.0f * scale));
        ImGui::BeginDisabled(!invalid.empty());
        if (editorui::Button("Create and Open", ButtonStyle::Primary, ImVec2(200.0f * scale, 0.0f)))
        {
            if (const auto layout = ProjectCreator::Create(desc, m_error))
            {
                static_cast<void>(Open(layout->GetRoot(), {}));
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (editorui::Button("Cancel", ButtonStyle::Normal, ImVec2(110.0f * scale, 0.0f)))
        {
            m_page = Page::Details;
            m_error.clear();
        }
    }

    void DrawOpenPath()
    {
        const float scale = Scale();
        Heading("Open a project");
        ImGui::Spacing();
        ImGui::TextWrapped("Paste a project folder or the path of its Project.rproject.");
        ImGui::Dummy(ImVec2(0.0f, 14.0f * scale));
        ImGui::SetNextItemWidth(520.0f * scale);
        editorui::TextField("##ManualProjectPath", m_path, "C:/Projects/MyGame");
        ImGui::Dummy(ImVec2(0.0f, 12.0f * scale));
        if (editorui::Button("Open", ButtonStyle::Primary, ImVec2(140.0f * scale, 0.0f)))
        {
            static_cast<void>(Open(core::Paths::FromUtf8(m_path).value_or(fs::path()), {}));
        }
        ImGui::SameLine();
        if (editorui::Button("Browse...", ButtonStyle::Normal, ImVec2(140.0f * scale, 0.0f)))
        {
            m_systemDialog = SystemDialog::Project;
        }
        ImGui::SameLine();
        if (editorui::Button("Cancel", ButtonStyle::Normal, ImVec2(120.0f * scale, 0.0f)))
        {
            m_page = Page::Details;
            m_error.clear();
        }
        ErrorText(m_error);
    }
};

ProjectHub::ProjectHub(ProjectHubDesc desc, editorui::DialogManager& dialogs)
    : m_impl(std::make_unique<Impl>())
{
    m_impl->m_desc = std::move(desc);
    m_impl->m_dialogs = &dialogs;
    m_impl->m_parent = Utf8(m_impl->m_desc.m_newProjectParent);
    const auto recent = m_impl->m_desc.m_recent.GetProjects();
    if (!recent.empty())
    {
        m_impl->Select(recent.front());
    }
    else if (!m_impl->m_desc.m_samples.empty())
    {
        m_impl->Select(m_impl->m_desc.m_samples.front());
    }
    m_impl->m_error = m_impl->m_desc.m_error;
    if (m_impl->m_desc.m_isCreating)
    {
        m_impl->m_page = Impl::Page::Create;
    }
}

ProjectHub::~ProjectHub() = default;

std::optional<RecentProject> ProjectHub::Draw()
{
    Impl& impl = *m_impl;
    impl.m_result.reset();
    const float scale = Scale();
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    const ImVec2 origin = viewport.Pos;
    const ImVec2 size = viewport.Size;
    const float sidebar = std::clamp(size.x * 0.29f, 300.0f * scale, 430.0f * scale);
    ImGui::SetNextWindowPos(origin);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("###ProjectHub", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                     | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    DrawBackdrop(drawList, origin, size, sidebar);
    impl.DrawSidebar(sidebar);
    ImGui::SameLine(0.0f, 0.0f);
    drawList.AddLine(ImVec2(origin.x + sidebar, origin.y), ImVec2(origin.x + sidebar, origin.y + size.y),
                     ImGui::GetColorU32(Palette().border), 1.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::BeginChild("##HubContent", ImVec2(0.0f, 0.0f));
    const float margin = editorui::EditorTheme::Get().GetMetrics().panelPaddingX * 4.0f;
    ImGui::Indent(margin);
    ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - margin);
    switch (impl.m_page)
    {
    case Impl::Page::Create: impl.DrawCreate(); break;
    case Impl::Page::OpenPath: impl.DrawOpenPath(); break;
    case Impl::Page::Details:
        impl.m_selected.m_root.empty() ? impl.DrawWelcome() : impl.DrawDetails();
        break;
    }
    ImGui::PopTextWrapPos();
    ImGui::Unindent(margin);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::End();
    return std::exchange(impl.m_result, std::nullopt);
}

void ProjectHub::ShowPendingDialog()
{
    Impl& impl = *m_impl;
    const Impl::SystemDialog dialog = std::exchange(impl.m_systemDialog, Impl::SystemDialog::None);
    if (dialog == Impl::SystemDialog::None)
    {
        return;
    }
    const bool isProject = dialog == Impl::SystemDialog::Project;
    const auto chosen =
        core::PlatformFileDialog::OpenFolders(isProject ? "Open Project" : "Choose the parent folder");
    if (!chosen)
    {
        // Without a dialog of the system, the path is written.
        if (isProject)
        {
            impl.m_page = Impl::Page::OpenPath;
        }
        else
        {
            impl.m_dialogs->ShowMessage("Parent folder", "Write the path of the folder in the field.");
        }
        return;
    }
    if (chosen->empty())
    {
        return;
    }
    if (!isProject)
    {
        impl.m_parent = Utf8(chosen->front());
    }
    else if (!impl.Open(chosen->front(), {}))
    {
        impl.m_dialogs->ShowMessage("Open Project", impl.m_error, editorui::MessageSeverity::Error);
    }
}

const RecentProjects& ProjectHub::GetRecent() const noexcept
{
    return m_impl->m_desc.m_recent;
}

bool ProjectHub::IsQuitRequested() const noexcept
{
    return m_impl->m_isQuitRequested;
}

} // namespace reality::editor
