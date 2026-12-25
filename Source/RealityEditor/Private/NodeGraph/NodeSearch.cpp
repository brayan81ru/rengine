#include <RealityEditor/NodeGraph/NodeSearch.h>

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <variant>

namespace reality::editor
{
namespace
{

std::string_view Text(const core::Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    const std::string* const text = found == metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? std::string_view(*text) : std::string_view();
}

std::string Lower(std::string_view text)
{
    std::string result(text);
    std::ranges::transform(result, result.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool HasAllWords(const std::string& haystack, std::string_view words)
{
    while (!words.empty())
    {
        const std::size_t space = words.find(' ');
        const std::string_view word = words.substr(0, space);
        words.remove_prefix(space == std::string_view::npos ? words.size() : space + 1);
        if (!word.empty() && haystack.find(word) == std::string::npos)
        {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<const core::NodeType*> NodeSearch::Find(const INodeGraphDocument& document, std::string_view text,
                                                    const std::optional<GraphPinRef>& wire)
{
    const core::NodeGraph& graph = document.GetContent().m_graph;
    const core::NodeGraphSchema& schema = graph.GetSchema();
    const core::PinDesc* end = nullptr;
    if (wire)
    {
        if (const core::GraphNode* const node = graph.FindNode(wire->m_node))
        {
            end = &(wire->m_isOutput ? node->m_type->m_outputs : node->m_type->m_inputs)[wire->m_pin];
        }
    }
    const std::string wanted = Lower(text);

    struct Found
    {
        const core::NodeType* m_type = nullptr;
        std::string_view m_family{};
        std::string_view m_category{};
        std::size_t m_order = 0; // Of the category.
        bool m_isExact = false; // Its pin has the type of the wire.
        bool m_startsWith = false;
    };
    std::vector<Found> found;
    std::vector<std::string_view> categories;
    for (const core::NodeType* const type : schema.GetNodeTypes())
    {
        if (document.IsUnique(*type))
        {
            continue;
        }
        const std::string_view name = Text(type->m_metadata, core::NodeMetadata::kDisplayName);
        const std::string_view category = Text(type->m_metadata, core::NodeMetadata::kCategory);
        const std::string words = Lower(std::string(name) + ' ' + type->m_name + ' ' + std::string(category) + ' '
                                        + std::string(Text(type->m_metadata, core::NodeMetadata::kTooltip)) + ' '
                                        + std::string(Text(type->m_metadata, core::NodeMetadata::kKeywords)));
        if (!HasAllWords(words, wanted))
        {
            continue;
        }
        bool isExact = false;
        if (end != nullptr)
        {
            bool fits = false;
            for (const core::PinDesc& pin : wire->m_isOutput ? type->m_inputs : type->m_outputs)
            {
                const bool takes = wire->m_isOutput ? schema.IsCompatible(end->m_type, pin.m_type)
                                                    : schema.IsCompatible(pin.m_type, end->m_type);
                fits = fits || takes;
                isExact = isExact || pin.m_type == end->m_type;
            }
            if (!fits)
            {
                continue;
            }
        }
        if (std::ranges::find(categories, category) == categories.end())
        {
            categories.push_back(category);
        }
        const std::string_view family = Text(type->m_metadata, core::NodeMetadata::kFamily);
        const auto same = family.empty() ? found.end() : std::ranges::find(found, family, &Found::m_family);
        const auto order =
            static_cast<std::size_t>(std::ranges::find(categories, category) - categories.begin());
        const Found entry{type,    family, category,
                          order,   isExact, !wanted.empty() && Lower(name).starts_with(wanted)};
        if (same == found.end())
        {
            found.push_back(entry);
        }
        else if (isExact && !same->m_isExact)
        {
            *same = entry;
        }
    }
    std::ranges::stable_sort(found, [](const Found& a, const Found& b) {
        return a.m_startsWith != b.m_startsWith ? a.m_startsWith : a.m_order < b.m_order;
    });
    std::vector<const core::NodeType*> result;
    result.reserve(found.size());
    for (const Found& entry : found)
    {
        result.push_back(entry.m_type);
    }
    return result;
}

std::vector<const core::NodeType*> NodeSearch::FindVariants(const INodeGraphDocument& document, core::NodeId node)
{
    std::vector<const core::NodeType*> result;
    const core::NodeGraph& graph = document.GetContent().m_graph;
    const core::GraphNode* const found = graph.FindNode(node);
    const std::string_view family =
        found != nullptr ? Text(found->m_type->m_metadata, core::NodeMetadata::kFamily) : std::string_view();
    if (family.empty())
    {
        return result;
    }
    for (const core::NodeType* const type : graph.GetSchema().GetNodeTypes())
    {
        if (type != found->m_type && Text(type->m_metadata, core::NodeMetadata::kFamily) == family)
        {
            result.push_back(type);
        }
    }
    return result;
}

} // namespace reality::editor
