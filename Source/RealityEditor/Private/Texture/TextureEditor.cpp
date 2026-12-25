#include <RealityEditor/Texture/TextureEditor.h>

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Assets/AssetSourceFinder.h>
#include <RealityEditor/Assets/CookPolicyReader.h>
#include <RealityEditor/Documents/AssetDocumentArea.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/Section.h>
#include <RealityEngine/ImGui/ImGuiImages.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

namespace reality::editor
{
namespace
{

// The zoom of the previous editor: the factor of a notch of the wheel, its limits and the margin of Fit.
constexpr float kZoomStep = 1.12f;
constexpr float kMinZoom = 0.01f;
constexpr float kMaxZoom = 64.0f;
constexpr float kFitMargin = 0.92f;
constexpr float kMaxExposureStops = 16.0f;

// The content of the engine, which no project may change.
constexpr std::string_view kEnginePrefix = "Engine/";

constexpr std::string_view kLinearSuffix = "_linear";
constexpr std::string_view kNormalSuffix = "_normal";

constexpr std::array kChannels{"RGB", "RGBA", "Red", "Green", "Blue", "Alpha", "Normal"};
static_assert(kChannels.size() == static_cast<std::size_t>(renderer::TexturePreviewChannel::Count));

// The types of the .rmeta, which the documents of the settings use. Once for all the editors.
const core::TypeRegistry& SettingsTypes()
{
    static const std::unique_ptr<core::TypeRegistry> types = [] {
        auto created = std::make_unique<core::TypeRegistry>();
        assetmeta::AssetMetaTypes::Register(*created);
        created->Freeze();
        return created;
    }();
    return *types;
}

// "Dir/Wood_linear.dds" and "Dir/Wood.dds" give "Dir/Wood".
std::string StemOf(std::string_view cookedPath, bool isSuffixRemoved)
{
    std::string_view stem = cookedPath.substr(0, cookedPath.rfind('.'));
    if (isSuffixRemoved)
    {
        for (const std::string_view suffix : {kLinearSuffix, kNormalSuffix})
        {
            if (stem.ends_with(suffix))
            {
                stem.remove_suffix(suffix.size());
                break;
            }
        }
    }
    return std::string(stem);
}

// The entries of the image of entry, one for each use: the one without suffix first. One of them is entry.
std::vector<const AssetCatalogEntry*> FindUses(const AssetCatalog& catalog, const AssetCatalogEntry& entry)
{
    // A source may be called "Wood_normal": only what comes from another file has suffixes of the cooker.
    const std::string stem = StemOf(entry.m_cookedPath, entry.m_file.empty());
    std::vector<const AssetCatalogEntry*> uses;
    for (const std::string_view suffix : {std::string_view(), kLinearSuffix, kNormalSuffix})
    {
        const AssetCatalogEntry* const found =
            catalog.Find(core::AssetId::FromPath(stem + std::string(suffix) + ".dds"));
        if (found != nullptr && (suffix.empty() || found->m_file.empty() || found->m_id == entry.m_id))
        {
            uses.push_back(found);
        }
    }
    return uses;
}

const char* UseName(const AssetCatalogEntry& entry)
{
    const std::string_view path = entry.m_cookedPath;
    const std::string_view stem = path.substr(0, path.rfind('.'));
    if (entry.m_file.empty() && stem.ends_with(kNormalSuffix))
    {
        return "Normal map";
    }
    if (entry.m_file.empty() && stem.ends_with(kLinearSuffix))
    {
        return "Linear data";
    }
    return "Color";
}

// Why there is nothing to edit: the content of the engine, or what another source gave.
std::string DescribeOrigin(const AssetCatalog& catalog, const AssetCatalogEntry& entry)
{
    if (entry.m_cookedPath.starts_with(kEnginePrefix))
    {
        return "Content of the engine: it can be seen, and not changed.";
    }
    for (const AssetCatalogEntry& other : catalog.GetData().m_entries)
    {
        if (!other.m_file.empty() && entry.m_cookedPath.starts_with(StemOf(other.m_cookedPath, false) + "/"))
        {
            return "It comes from " + other.m_path + ": change that file to change it.";
        }
    }
    return "It has no source file of its own: it comes from another one.";
}

// Null: without a source of its own in the project.
std::unique_ptr<AssetMetaDocument> OpenSettings(const AssetCatalog& catalog, core::AssetId asset,
                                                std::vector<std::string>& errors)
{
    const AssetCatalogEntry* const entry = catalog.Find(asset);
    if (entry == nullptr || entry->m_cookedPath.starts_with(kEnginePrefix))
    {
        return nullptr;
    }
    // The settings of an image are those of all its uses.
    for (const AssetCatalogEntry* const use : FindUses(catalog, *entry))
    {
        if (use->m_file.empty())
        {
            continue;
        }
        const AssetCatalogDesc& desc = catalog.GetDesc();
        auto source = AssetSourceFinder::Find(desc, use->m_file);
        if (!source)
        {
            return nullptr;
        }
        if (auto policy = CookPolicyReader::Read(desc, SettingsTypes(), errors))
        {
            const std::string paths[] = {source->second};
            return AssetMetaDocument::Open(SettingsTypes(), std::move(source->first), paths, std::move(*policy),
                                           errors);
        }
    }
    return nullptr;
}

const char* FormatName(core::DxgiFormat format) noexcept
{
    using Format = core::DxgiFormat;
    switch (format)
    {
    case Format::R32G32B32A32Float: return "RGBA32 float";
    case Format::R16G16B16A16Float: return "RGBA16 float";
    case Format::R16G16B16A16Unorm: return "RGBA16";
    case Format::R11G11B10Float: return "R11G11B10 float";
    case Format::R8G8B8A8Unorm:
    case Format::R8G8B8A8UnormSrgb: return "RGBA8";
    case Format::R16G16Float: return "RG16 float";
    case Format::R32Float: return "R32 float";
    case Format::R8G8Unorm: return "RG8";
    case Format::R16Float: return "R16 float";
    case Format::R16Unorm: return "R16";
    case Format::R8Unorm: return "R8";
    case Format::Bc1Unorm:
    case Format::Bc1UnormSrgb: return "BC1";
    case Format::Bc2Unorm:
    case Format::Bc2UnormSrgb: return "BC2";
    case Format::Bc3Unorm:
    case Format::Bc3UnormSrgb: return "BC3";
    case Format::Bc4Unorm:
    case Format::Bc4Snorm: return "BC4";
    case Format::Bc5Unorm:
    case Format::Bc5Snorm: return "BC5";
    case Format::Bc6hUf16:
    case Format::Bc6hSf16: return "BC6H";
    case Format::Bc7Unorm:
    case Format::Bc7UnormSrgb: return "BC7";
    case Format::Unknown: break;
    }
    return "Unknown";
}

void Fact(const char* label, const char* tooltip, const char* value)
{
    editorui::PropertyRow row({.label = label, .tooltip = tooltip});
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(value);
    static_cast<void>(row.End());
}

// The sRGB of the theme as the linear color that the pass takes. IEC 61966-2-1.
glm::vec3 ToLinear(const ImVec4& color) noexcept
{
    const auto decode = [](float value) {
        return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
    };
    return {decode(color.x), decode(color.y), decode(color.z)};
}

// The corner of the image in the area, in pixels: whole ones, so that 1:1 is exact.
glm::vec2 OriginOf(const glm::vec2& extent, const glm::vec2& size, const glm::vec2& pan) noexcept
{
    return glm::floor((extent - size) * 0.5f + pan);
}

} // namespace

std::unique_ptr<IAssetDocument> TextureEditor::Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                    std::vector<std::string>& errors)
{
    const std::vector<const AssetCatalogEntry*> uses = FindUses(context.m_catalog, entry);
    if (std::ranges::none_of(uses, [](const AssetCatalogEntry* use) { return use->m_isCooked; }))
    {
        errors.push_back(entry.m_path + " is not cooked yet.");
        return nullptr;
    }
    // Without settings the texture is still seen.
    auto settings = OpenSettings(context.m_catalog, entry.m_id, errors);
    errors.clear();
    return std::unique_ptr<IAssetDocument>(new TextureEditor(context, entry, std::move(settings)));
}

TextureEditor::TextureEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                             std::unique_ptr<AssetMetaDocument> settings)
    : m_context(context)
    , m_asset(entry.m_id)
    , m_name("settings of " + entry.m_name)
    , m_settings(std::move(settings))
    , m_settingsView(context.m_inspectors, &context.m_picker)
    , m_image(context.m_images.Reserve())
{
    m_settingsView.SetAutoHeight();
    m_shown = m_asset;
    OnAssetsChanged();
}

TextureEditor::~TextureEditor() = default;

void TextureEditor::Draw(const AssetDocumentArea& area)
{
    if (!m_loading.IsNull() && m_loading.GetStatus() != core::AssetLoadStatus::Pending)
    {
        const std::optional<TextureFacts> previous = m_facts;
        m_facts.reset();
        if (const core::TextureView* const texture = m_loading.Get())
        {
            m_facts = TextureFacts::Read(*texture);
            m_mip = std::min(m_mip, m_facts->m_mipCount - 1);
            if (!previous || previous->m_width != m_facts->m_width || previous->m_height != m_facts->m_height)
            {
                m_isFitWanted = true;
            }
        }
        m_loading = {};
    }

    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const float margin = 8.0f * editorui::EditorTheme::Get().GetScale();
    const ImVec2 position = area.m_rect.position;
    const ImVec2 size = area.m_rect.size;
    const ImVec2 density = ImGui::GetIO().DisplayFramebufferScale;
    const rhi::Extent2D extent =
        m_size.Update({static_cast<std::uint32_t>(std::max(std::round(size.x * density.x), 0.0f)),
                       static_cast<std::uint32_t>(std::max(std::round(size.y * density.y), 0.0f))},
                      area.m_isResizing, area.m_seconds);
    if (size.x < 1.0f || size.y < 1.0f)
    {
        return;
    }
    const glm::vec2 pixels(static_cast<float>(extent.width), static_cast<float>(extent.height));
    const bool isShown = m_facts && m_facts->m_layerCount == 1 && !extent.IsEmpty();
    if (isShown && m_isFitWanted)
    {
        m_zoom = std::clamp(std::min(pixels.x / static_cast<float>(m_facts->m_width),
                                     pixels.y / static_cast<float>(m_facts->m_height))
                                * kFitMargin,
                            kMinZoom, kMaxZoom);
        m_pan = glm::vec2(0.0f);
        m_isFitWanted = false;
    }

    ImGui::SetCursorScreenPos(position);
    ImGui::InvisibleButton("##Texture", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool isHovered = ImGui::IsItemHovered();
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY); // It zooms, and does not scroll the window.
    const ImGuiIO& io = ImGui::GetIO();
    // Pixels of the image for each unit of the screen.
    const glm::vec2 scale = pixels / glm::vec2(size.x, size.y);
    if (!area.m_isInputBlocked)
    {
        if (isHovered && io.MouseWheel != 0.0f && isShown)
        {
            const float zoom = std::clamp(m_zoom * std::pow(kZoomStep, io.MouseWheel), kMinZoom, kMaxZoom);
            // The texel under the mouse stays there.
            const glm::vec2 mouse =
                glm::vec2(io.MousePos.x - position.x, io.MousePos.y - position.y) * scale - pixels * 0.5f;
            m_pan = mouse - (mouse - m_pan) * (zoom / m_zoom);
            m_zoom = zoom;
        }
        if (ImGui::IsItemActive())
        {
            m_pan += glm::vec2(io.MouseDelta.x, io.MouseDelta.y) * scale;
        }
        if (isHovered && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false))
        {
            m_isFitWanted = true;
        }
    }

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 end(position.x + size.x, position.y + size.y);
    drawList.PushClipRect(position, end, true);
    if (!extent.IsEmpty())
    {
        drawList.AddImage(static_cast<ImTextureID>(m_image), position, end);
    }
    const auto text = [&](const ImVec2& at, const char* value) {
        drawList.AddText(ImVec2(at.x + 1.0f, at.y + 1.0f), ImGui::GetColorU32(palette.overlayShadow), value);
        drawList.AddText(at, ImGui::GetColorU32(palette.overlayText), value);
    };
    if (isShown)
    {
        const glm::vec2 texture = glm::vec2(static_cast<float>(m_facts->m_width),
                                            static_cast<float>(m_facts->m_height))
            * m_zoom;
        if (!m_isTiled)
        {
            const glm::vec2 origin = OriginOf(pixels, texture, m_pan) / scale;
            const glm::vec2 far = origin + texture / scale;
            drawList.AddRect(ImVec2(position.x + origin.x - 1.0f, position.y + origin.y - 1.0f),
                             ImVec2(position.x + far.x + 1.0f, position.y + far.y + 1.0f),
                             ImGui::GetColorU32(palette.borderStrong));
        }
        char info[64];
        std::snprintf(info, sizeof(info), "%ux%u  mip %u  %.0f%%", std::max(m_facts->m_width >> m_mip, 1u),
                      std::max(m_facts->m_height >> m_mip, 1u), m_mip, static_cast<double>(m_zoom) * 100.0);
        text(ImVec2(position.x + margin, end.y - ImGui::GetTextLineHeight() - margin), info);
    }
    else
    {
        const char* const message = !m_loading.IsNull() ? "Loading..."
            : !m_facts                                  ? "The texture cannot be read"
                                                        : "Only textures of two dimensions are previewed";
        const ImVec2 measured = ImGui::CalcTextSize(message);
        text(ImVec2(position.x + (size.x - measured.x) * 0.5f, position.y + margin), message);
    }
    drawList.PopClipRect();
}

void TextureEditor::DrawDetails()
{
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (entry == nullptr)
    {
        ImGui::TextWrapped("This asset is no longer in the project.");
        return;
    }
    editorui::Badge(AssetPresentation::GetTypeName(entry->m_type), editorui::EditorTheme::Get().GetPalette().accent);
    ImGui::SameLine();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        ImGui::TextUnformatted(entry->m_name.c_str());
    }
    ImGui::TextDisabled("%s", entry->m_path.c_str());
    ImGui::Separator();

    if (editorui::SectionHeader("Texture", editorui::Icon::Texture))
    {
        if (m_variants.size() > 1)
        {
            editorui::PropertyRow row(
                {.label = "Use", .tooltip = "The image is cooked once for each use that the materials make of it."});
            const AssetCatalogEntry* const shown = m_context.m_catalog.Find(m_shown);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##Use", shown != nullptr ? UseName(*shown) : ""))
            {
                for (const core::AssetId id : m_variants)
                {
                    const AssetCatalogEntry* const use = m_context.m_catalog.Find(id);
                    if (use == nullptr || !ImGui::Selectable(UseName(*use), id == m_shown) || id == m_shown)
                    {
                        continue;
                    }
                    m_shown = id;
                    m_channel = std::string_view(UseName(*use)) == "Normal map"
                        ? renderer::TexturePreviewChannel::Normal
                        : renderer::TexturePreviewChannel::Rgb;
                    m_loading = m_context.m_session.GetLoader().Load<core::TextureView>(m_shown);
                }
                ImGui::EndCombo();
            }
            static_cast<void>(row.End());
        }
        if (m_facts)
        {
            const TextureFacts& facts = *m_facts;
            char value[64];
            std::snprintf(value, sizeof(value), "%u x %u", facts.m_width, facts.m_height);
            Fact("Dimensions", "Texels of mip 0, as cooked.", value);
            Fact("Format", "Of the texels in the GPU.", FormatName(facts.m_format));
            std::snprintf(value, sizeof(value), "%u", facts.m_mipCount);
            Fact("Mips", "Levels of the chain.", value);
            if (facts.m_layerCount > 1)
            {
                std::snprintf(value, sizeof(value), "%u", facts.m_layerCount);
                Fact("Layers", "Of the array, or faces of the cube.", value);
            }
            Fact("Color space", "How the shaders read the texels.", facts.m_isSrgb ? "sRGB" : "Linear");
            Fact("HDR", "Floating point values.", facts.m_isHdr ? "Yes" : "No");
            const double bytes = static_cast<double>(facts.m_byteSize);
            std::snprintf(value, sizeof(value), bytes >= 1048576.0 ? "%.2f MiB" : "%.1f KiB",
                          bytes >= 1048576.0 ? bytes / 1048576.0 : bytes / 1024.0);
            Fact("Memory", "What the texels of all the mips take in the GPU.", value);
        }
        else
        {
            editorui::MutedText("Reading the texture...");
        }
    }

    if (m_facts && editorui::SectionHeader("Preview", editorui::Icon::Eye))
    {
        if (m_facts->m_mipCount > 1)
        {
            editorui::PropertyRow row({.label = "Mip", .tooltip = "The level that is shown, at the size of mip 0."});
            int mip = static_cast<int>(m_mip);
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::SliderInt("##Mip", &mip, 0, static_cast<int>(m_facts->m_mipCount) - 1, "%d",
                             ImGuiSliderFlags_AlwaysClamp);
            m_mip = static_cast<std::uint32_t>(mip);
            static_cast<void>(row.End());
        }
        {
            editorui::PropertyRow row({.label = "Channel",
                                       .tooltip = "RGBA is over a checkerboard. Normal rebuilds Z, as the materials do."});
            int channel = static_cast<int>(m_channel);
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::Combo("##Channel", &channel, kChannels.data(), static_cast<int>(kChannels.size()));
            m_channel = static_cast<renderer::TexturePreviewChannel>(channel);
            static_cast<void>(row.End());
        }
        if (m_facts->m_isHdr)
        {
            editorui::PropertyRow row(
                {.label = "Exposure", .tooltip = "Stops that multiply the values before they are clamped."});
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::SliderFloat("##Exposure", &m_exposureStops, -kMaxExposureStops, kMaxExposureStops, "%+.1f EV");
            static_cast<void>(row.End());
        }
        {
            editorui::PropertyRow row({.label = "Tiling", .tooltip = "Repeats the image, to see its seams."});
            ImGui::Checkbox("##Tiling", &m_isTiled);
            static_cast<void>(row.End());
        }
        {
            editorui::PropertyRow row({.label = "Filtered", .tooltip = "Bilinear filtering instead of the texels."});
            ImGui::Checkbox("##Filtered", &m_isLinearFiltered);
            static_cast<void>(row.End());
        }
        {
            editorui::PropertyRow row(
                {.label = "View", .tooltip = "The wheel zooms to the mouse and dragging moves. F fits."});
            if (editorui::Button("Fit"))
            {
                m_isFitWanted = true;
            }
            ImGui::SameLine();
            if (editorui::Button("1:1"))
            {
                m_zoom = 1.0f;
                m_pan = glm::vec2(0.0f);
                m_isFitWanted = false;
            }
            static_cast<void>(row.End());
        }
    }

    if (!editorui::SectionHeader("Import and Cooking Settings", editorui::Icon::Sliders))
    {
        return;
    }
    if (m_settings)
    {
        m_settingsView.Draw(*m_settings);
    }
    else
    {
        ImGui::PushTextWrapPos(0.0f);
        editorui::MutedText(DescribeOrigin(m_context.m_catalog, *entry).c_str());
        ImGui::PopTextWrapPos();
    }
}

PreviewFrame TextureEditor::GetPreviewFrame() const
{
    PreviewFrame result;
    result.m_extent = m_size.Get();
    result.m_image = m_image;
    if (!m_facts || m_facts->m_layerCount != 1 || result.m_extent.IsEmpty() || m_isFitWanted)
    {
        return result;
    }
    renderer::TexturePreviewProxy& texture = result.m_texture.emplace();
    texture.texture = m_shown;
    texture.mip = m_mip;
    texture.channel = m_channel;
    texture.size =
        glm::vec2(static_cast<float>(m_facts->m_width), static_cast<float>(m_facts->m_height)) * m_zoom;
    texture.origin = OriginOf(
        glm::vec2(static_cast<float>(result.m_extent.width), static_cast<float>(result.m_extent.height)), texture.size,
        m_pan);
    texture.exposureStops = m_facts->m_isHdr ? m_exposureStops : 0.0f;
    texture.isLinearFiltered = m_isLinearFiltered;
    texture.isTiled = m_isTiled;
    texture.background = ToLinear(editorui::EditorTheme::Get().GetPalette().windowBg);
    return result;
}

// Cooked again: what was read is shown until the new one is.
void TextureEditor::OnAssetsChanged()
{
    m_variants.clear();
    if (const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset))
    {
        for (const AssetCatalogEntry* const use : FindUses(m_context.m_catalog, *entry))
        {
            if (use->m_isCooked)
            {
                m_variants.push_back(use->m_id);
            }
        }
    }
    if (!m_variants.empty() && std::ranges::find(m_variants, m_shown) == m_variants.end())
    {
        m_shown = m_variants.front();
    }
    m_loading = m_context.m_session.GetLoader().Load<core::TextureView>(m_shown);
    if (!HasUnappliedChanges())
    {
        std::vector<std::string> errors;
        m_settings = OpenSettings(m_context.m_catalog, m_asset, errors);
    }
}

bool TextureEditor::HasUnappliedChanges() const
{
    return m_settings && m_settings->IsModified();
}

bool TextureEditor::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    m_settings->GetSession().Finish();
    std::vector<std::string> errors;
    const std::vector<std::string> applied = m_settings->Apply(errors);
    if (!applied.empty() && m_context.m_cook)
    {
        m_context.m_cook();
    }
    if (!errors.empty())
    {
        std::string message;
        for (const std::string& error : errors)
        {
            message += (message.empty() ? "" : "\n") + error;
        }
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Save failed", message);
        return false;
    }
    m_context.m_toasts.Show(editorui::MessageSeverity::Success, "Saved the " + m_name);
    return true;
}

void TextureEditor::DiscardChanges()
{
    std::vector<std::string> errors;
    m_settings = OpenSettings(m_context.m_catalog, m_asset, errors);
}

void TextureEditor::Undo()
{
    if (m_settings)
    {
        m_settings->GetSession().Finish();
        static_cast<void>(m_settings->GetHistory().Undo());
    }
}

void TextureEditor::Redo()
{
    if (m_settings)
    {
        m_settings->GetSession().Finish();
        static_cast<void>(m_settings->GetHistory().Redo());
    }
}

void TextureEditor::EndFrame()
{
    if (m_settings)
    {
        m_settings->GetSession().EndFrame();
    }
}

} // namespace reality::editor
