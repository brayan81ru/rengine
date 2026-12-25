#pragma once

#include <cstdint>

namespace reality::editor
{

// One of the values of an integer CVar that is an enum or only accepts some numbers.
struct RenderChoice
{
    std::int32_t m_value = 0;
    const char* m_name = ""; // "Contact Hardening (PCSS)", "2048".
};

} // namespace reality::editor
