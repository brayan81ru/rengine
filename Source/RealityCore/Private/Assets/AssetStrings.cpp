#include <RealityCore/Assets/AssetStrings.h>

#include <RealityCore/Platform/Utf8.h>

namespace reality::core
{

bool AssetStrings::IsValid(FileString string) const noexcept
{
    if (string.m_size == 0)
    {
        return string.m_offset == 0;
    }
    if (string.m_offset > m_section.size() || string.m_size > m_section.size() - string.m_offset)
    {
        return false;
    }
    const std::string_view text = Get(string);
    return text.find('\0') == std::string_view::npos && Utf8::IsValid(text);
}

} // namespace reality::core
