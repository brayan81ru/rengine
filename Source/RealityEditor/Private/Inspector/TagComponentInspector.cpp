#include "TagComponentInspector.h"

#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Properties/PropertyReading.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/TextField.h>
#include <RealityEngine/Transform/Tag.h>
#include <RealityEngine/Transform/TagNames.h>

#include <imgui.h>

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <vector>

namespace reality::editor
{

void TagComponentInspector::Draw(const InspectorContext& context, const PropertyHandle& component)
{
    const PropertyHandle property = component.GetChild("Tags");
    PropertyReading reading = property.Read();
    std::vector<engine::Tag>* const tags = reading.m_value.Get<std::vector<engine::Tag>>();
    if (tags == nullptr)
    {
        return;
    }
    if (reading.IsMixed())
    {
        editorui::MutedText("The selected entities have different tags.");
        return;
    }
    for (std::size_t i = 0; i < tags->size(); ++i)
    {
        char number[24];
        std::snprintf(number, sizeof(number), "0x%016" PRIX64, (*tags)[i].m_value);
        const std::string text = context.tags != nullptr ? context.tags->GetText((*tags)[i]) : std::string(number);
        ImGui::PushID(static_cast<int>(i));
        const bool isRemoved = editorui::IconButton("##RemoveTag", editorui::Icon::Trash, "Remove tag");
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopID();
        if (isRemoved)
        {
            tags->erase(tags->begin() + static_cast<std::ptrdiff_t>(i));
            static_cast<void>(context.session.SetOnce(property, reading.m_value, "Remove Tag"));
            return;
        }
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    const editorui::EditResult result = editorui::TextField("##NewTag", m_name, "Add tag, then Enter");
    if (result.cancelled)
    {
        m_name.clear();
    }
    if (result.finished && !m_name.empty())
    {
        const engine::Tag tag = context.tags != nullptr ? context.tags->Add(m_name) : engine::Tag::FromName(m_name);
        const auto position = std::ranges::lower_bound(*tags, tag);
        if (position == tags->end() || *position != tag)
        {
            tags->insert(position, tag);
            static_cast<void>(context.session.SetOnce(property, reading.m_value, "Add Tag"));
        }
        m_name.clear();
    }
}

} // namespace reality::editor
