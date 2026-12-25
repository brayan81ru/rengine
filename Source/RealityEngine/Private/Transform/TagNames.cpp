#include <RealityEngine/Transform/TagNames.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>

#include "Scene/SceneLog.h"

#include <algorithm>
#include <cstddef>
#include <format>

namespace reality::engine
{

Tag TagNames::Add(std::string_view name)
{
    REALITY_ASSERT(!name.empty());
    const Tag tag = Tag::FromName(name);
    if (name.empty())
    {
        return tag;
    }
    const auto [found, isNew] = m_names.try_emplace(tag, name);
    if (!isNew && found->second != name)
    {
        REALITY_LOG(LogScene, Error, "The tags {} and {} have the same hash: the second one has no name",
                    found->second, name);
    }
    return tag;
}

std::string_view TagNames::Find(Tag tag) const noexcept
{
    const auto found = m_names.find(tag);
    return found != m_names.end() ? std::string_view(found->second) : std::string_view();
}

std::string TagNames::GetText(Tag tag) const
{
    const std::string_view name = Find(tag);
    return name.empty() ? std::format("0x{:016X}", tag.m_value) : std::string(name);
}

std::vector<std::string_view> TagNames::GetAll() const
{
    std::vector<std::string_view> names;
    names.reserve(m_names.size());
    for (const auto& [tag, name] : m_names)
    {
        names.emplace_back(name);
    }
    std::ranges::sort(names);
    return names;
}

std::string TagNames::Write() const
{
    std::string text;
    for (const std::string_view name : GetAll())
    {
        text += name;
        text += '\n';
    }
    return text;
}

void TagNames::Read(std::string_view text)
{
    while (!text.empty())
    {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        if (line.find_first_not_of(" \t") != std::string_view::npos)
        {
            Add(line);
        }
    }
}

} // namespace reality::engine
