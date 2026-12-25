#include "RenderSettingLookup.h"

#include <RealityEditor/Project/RenderSettingGroups.h>

namespace reality::editor
{

const RenderSetting* RenderSettingLookup::Find(std::string_view cvar) noexcept
{
    for (const RenderSettingGroup& group : RenderSettingGroups::GetAll())
    {
        for (const std::span<const RenderSetting> settings : {group.m_settings, group.m_advanced})
        {
            for (const RenderSetting& setting : settings)
            {
                if (setting.m_cvar == cvar)
                {
                    return &setting;
                }
            }
        }
    }
    return nullptr;
}

std::string RenderSettingLookup::FormatChoice(const RenderSetting& setting, std::int32_t value)
{
    for (const RenderChoice& choice : setting.m_choices)
    {
        if (choice.m_value == value)
        {
            return choice.m_name;
        }
    }
    return std::to_string(value);
}

} // namespace reality::editor
