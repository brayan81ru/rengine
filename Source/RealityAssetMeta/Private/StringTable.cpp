#include <RealityAssetMeta/StringTable.h>

#include <RealityCore/Assert/Assert.h>

#include <cstdint>
#include <cstring>

namespace reality::assetmeta
{

void StringTable::Add(std::string_view text)
{
    if (!text.empty())
    {
        m_texts.emplace(text);
    }
}

std::vector<std::byte> StringTable::Build()
{
    std::vector<std::byte> bytes;
    for (const std::string& text : m_texts)
    {
        const std::size_t offset = bytes.size();
        bytes.resize(offset + text.size());
        std::memcpy(bytes.data() + offset, text.data(), text.size());
        m_locations[text] = {static_cast<std::uint32_t>(offset), static_cast<std::uint32_t>(text.size())};
    }
    return bytes;
}

core::FileString StringTable::Find(std::string_view text) const
{
    if (text.empty())
    {
        return {};
    }
    const auto found = m_locations.find(text);
    REALITY_ASSERT_MSG(found != m_locations.end(), "the text was not added before Build");
    return found != m_locations.end() ? found->second : core::FileString{};
}

} // namespace reality::assetmeta
