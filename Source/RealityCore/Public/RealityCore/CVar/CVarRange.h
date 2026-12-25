#pragma once

#include <limits>

namespace reality::core
{

// What the editor shows of a numeric CVar besides its help. Only for presentation: Set does not clamp, and whoever reads
// the CVar still does.
//
//   CVar<float> CVarSpeed("sys.Editor.Camera.Speed", 5.0f, "...", CVarFlags::None, {.m_min = 0.01, .m_unit = "m/s"});
//
// A value type. m_unit is not copied: a literal.
struct CVarRange
{
    double m_min = -std::numeric_limits<double>::infinity();
    double m_max = std::numeric_limits<double>::infinity(); // Not smaller than m_min.
    double m_step = 0.0; // 0: the one of the field.
    const char* m_unit = nullptr; // UTF-8.
};

} // namespace reality::core
