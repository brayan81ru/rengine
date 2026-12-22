#include <RealityEditorUI/Theme/EditorFonts.h>

#include <RealityCore/Assert/Assert.h>

#include "Embedded/Phosphor.h"
#include "Embedded/RobotoBold.h"
#include "Embedded/RobotoMedium.h"
#include "Embedded/RobotoRegular.h"

#include <imgui.h>

namespace reality::editorui
{
namespace
{

ImFont* AddFont(ImFontAtlas& atlas, const unsigned char* data, std::size_t size, float pixels, ImFontConfig config)
{
    // The bytes live in the executable: the atlas reads them while it exists, and must not free them.
    config.FontDataOwnedByAtlas = false;
    ImFont* const font = atlas.AddFontFromMemoryTTF(const_cast<unsigned char*>(data), static_cast<int>(size), pixels,
                                                    &config);
    REALITY_ASSERT_MSG(font != nullptr, "An embedded font could not be loaded");
    return font;
}

ImFontConfig TextConfig()
{
    // As the previous editor of the author (C) Brayan Rivas rasterized its text.
    ImFontConfig config;
    config.OversampleH = 2;
    config.OversampleV = 1;
    config.PixelSnapH = true;
    return config;
}

} // namespace

void EditorFonts::AddTo(ImFontAtlas& atlas)
{
    REALITY_ASSERT_MSG(atlas.Fonts.Size == 0, "The fonts of the editor must be the first of the atlas");

    const auto add = [&atlas](const unsigned char* data, std::size_t size, FontRole role) {
        return AddFont(atlas, data, size, GetFontSize(role), TextConfig());
    };
    // Body first: it is the default font of Dear ImGui. Small is the same face: the size is chosen when drawing.
    ImFont* const regular = add(embedded::kRobotoRegular, embedded::kRobotoRegularSize, FontRole::Body);
    m_fonts[static_cast<std::size_t>(FontRole::Body)] = regular;
    m_fonts[static_cast<std::size_t>(FontRole::Small)] = regular;
    m_fonts[static_cast<std::size_t>(FontRole::Strong)] =
        add(embedded::kRobotoMedium, embedded::kRobotoMediumSize, FontRole::Strong);
    m_fonts[static_cast<std::size_t>(FontRole::Title)] =
        add(embedded::kRobotoBold, embedded::kRobotoBoldSize, FontRole::Title);
    m_iconFont = AddFont(atlas, embedded::kPhosphor, embedded::kPhosphorSize, GetFontSize(FontRole::Body), {});
}

ImFont* EditorFonts::GetFont(FontRole role) const noexcept
{
    const auto index = static_cast<std::size_t>(role);
    return index < m_fonts.size() ? m_fonts[index] : nullptr;
}

} // namespace reality::editorui
