#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace reality::editor
{

struct RenderSetting;

// Searches in the tables of RenderSettingGroups.
class RenderSettingLookup
{
public:
    RenderSettingLookup() = delete;

    static const RenderSetting* Find(std::string_view cvar) noexcept; // nullptr: in no group.

    // The name of the choice, or the number.
    static std::string FormatChoice(const RenderSetting& setting, std::int32_t value);
};

} // namespace reality::editor
