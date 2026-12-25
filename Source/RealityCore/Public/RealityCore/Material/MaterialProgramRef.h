#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <tuple>

namespace reality::core
{

// A material shader and the values of its options, by name. What the cooker, a recording and the renderer exchange; see
// PipelineSetProgram for its form in a file.
struct MaterialProgramRef
{
    std::string m_shader{}; // MaterialShaderDesc::m_name.
    std::map<std::string, std::uint32_t> m_options{}; // By MaterialOptionDesc::m_name. A missing one has its default.

    bool operator==(const MaterialProgramRef&) const = default;

    // Not operator<=>: std::map does not have it in every supported libc++.
    friend bool operator<(const MaterialProgramRef& a, const MaterialProgramRef& b)
    {
        return std::tie(a.m_shader, a.m_options) < std::tie(b.m_shader, b.m_options);
    }
};

} // namespace reality::core
